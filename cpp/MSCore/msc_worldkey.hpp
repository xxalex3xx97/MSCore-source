// FILE: cpp/MSCore/msc_worldkey.hpp
// POST: also hooks post; LoadExistingGame post sets ready when FinalizeLoadGame pre never fired; worldkey_read has a 15 s ready fallback (LoadingMode > 0).
// WHAT: world key = which save is loaded, for per-save mod settings. Hooks (pre) on DMSWorldSubsystem StartNewGame, LoadExistingGame, SaveGame,
//       FinalizeLoadGame; slot name = the function's first StrProperty parameter (found by reflection, no fixed offset). Fallback: DMSGameSubsystem.LoadingSlotName / LoadingMode.
// WHY: key rules and state machine are pure, in msc_worldkey_logic.hpp (tested). This file only reads the game and publishes the result.
// OUT: Mods\MSCore\world_key.txt = gen<TAB>ready<TAB>key, written atomically (tmp + MoveFileEx) on every change. Export MSCore_world_key, Lua MSCore.world.key()/gen().
// UNVERIFIED (no game probe yet): that the four function paths exist, that the slot is the first StrProperty param, LoadingSlotName/LoadingMode meaning. The arm step logs each hook and its params.
// SAFETY: every raw read in seh_run / ms_rd_seh; a fault turns module 'worldkey' off (kill switch module_disable("worldkey")). Callbacks never throw.
// CAPS: module 'worldkey' (worldkey_resolve at startup). USED BY: dllmain.cpp.
#pragma once
#include <mutex>
#include <string>
#include "msc_worldkey_logic.hpp"

namespace
{
    struct WkHook { const wchar_t* path; int kind; size_t off; bool has_off; bool armed; bool pre_seen = false; bool post_seen = false; };   // kind: 0 new, 1 load, 2 save, 3 finalize
    WkHook g_wk_hooks[4] = {
        { L"/Script/MainSequence.DMSWorldSubsystem:StartNewGame", 0, 0, false, false },
        { L"/Script/MainSequence.DMSWorldSubsystem:LoadExistingGame", 1, 0, false, false },
        { L"/Script/MainSequence.DMSWorldSubsystem:SaveGame", 2, 0, false, false },
        { L"/Script/MainSequence.DMSWorldSubsystem:FinalizeLoadGame", 3, 0, false, false } };
    std::mutex g_wk_mx;
    WkState g_wk;
    ULONGLONG g_wk_chg = 0;   // tick of the last state change, for the ready fallback
    std::wstring g_wk_file;   // set by worldkey_set_dir

    void worldkey_resolve() { static bool done = false; if (done) return; done = true; caps_add("worldkey", true, ""); }
    void worldkey_set_dir(const std::wstring& dir) { std::lock_guard<std::mutex> lk(g_wk_mx); g_wk_file = dir + L"\\world_key.txt"; }

    std::string wk_utf8(const std::wstring& w)
    {
        if (w.empty()) return {};
        const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
        std::string o(n > 0 ? n : 0, '\0');
        if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &o[0], n, nullptr, nullptr);
        return o;
    }

    // caller holds g_wk_mx. Atomic file write; false on failure (state stays in memory, export still works).
    bool wk_publish_locked()
    {
        if (g_wk_file.empty()) return false;
        const std::string line = wk_line(g_wk);
        const std::wstring tmp = g_wk_file + L".tmp";
        HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        DWORD wr = 0;
        const bool ok = WriteFile(h, line.data(), static_cast<DWORD>(line.size()), &wr, nullptr) && wr == line.size();
        CloseHandle(h);
        if (!ok) { DeleteFileW(tmp.c_str()); return false; }
        return MoveFileExW(tmp.c_str(), g_wk_file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
    }

    // WHAT: reads DMSGameSubsystem.LoadingSlotName (empty when unreadable) and LoadingMode (-1 unreadable).
    std::string wk_loading_slot(int& mode)
    {
        mode = -1;
        std::wstring name;
        seh_run([&] {
            UObject* gs = first_of(STR("DMSGameSubsystem"));
            if (!alive(gs)) return;
            FProperty* p = gs->GetPropertyByNameInChain(STR("LoadingSlotName"));
            if (p && p->GetClass().GetFName().ToString() == STR("StrProperty"))
            {
                auto* fs = gs->GetValuePtrByPropertyNameInChain<FString>(STR("LoadingSlotName"));
                if (fs) name = std::wstring(**fs);
            }
            int32_t m = 0;
            if (get_int_prop(gs, STR("LoadingMode"), m)) mode = m;
        });
        return wk_utf8(name);
    }

    void wk_hook_pre(RC::Unreal::UnrealScriptFunctionCallableContext& ctx, void* data)
    {
        try
        {
            if (!module_ok(STR("worldkey")) || !data) return;
            WkHook* hk = static_cast<WkHook*>(data);
            if (!hk->pre_seen) { hk->pre_seen = true; msc_log(STR("world key hook fired ") + std::wstring(hk->path) + STR(" pre")); }
            std::string slot;
            if (hk->has_off)
            {
                uint8_t* base = ctx.TheStack.Locals();
                std::wstring w;
                if (base) seh_run([&] { w = std::wstring(**reinterpret_cast<FString*>(base + hk->off)); });
                slot = wk_utf8(w);
            }
            int mode = -1;
            std::string fb;
            if (hk->kind == 3) fb = wk_loading_slot(mode);
            std::lock_guard<std::mutex> lk(g_wk_mx);
            bool ch = false;
            if (hk->kind == 0) ch = wk_new_game(g_wk);
            else if (hk->kind == 1) ch = wk_load_begin(g_wk, slot);
            else if (hk->kind == 2) ch = wk_save(g_wk, slot);
            else ch = wk_finalize(g_wk, fb);
            if (ch) { g_wk_chg = GetTickCount64(); wk_publish_locked(); msc_log(STR("world key kind=") + std::to_wstring(hk->kind) + STR(" gen=") + std::to_wstring(g_wk.gen) + STR(" ready=") + std::to_wstring(g_wk.ready) + STR(" key=") + widen(g_wk.key)); }
        }
        catch (...) { module_disable(STR("worldkey"), STR("hook exception")); }
    }
    // POST hook: logs the first fire. LoadExistingGame post = load call returned; if FinalizeLoadGame pre never fired, take it as ready (only when the load hook set a key).
    void wk_hook_post(RC::Unreal::UnrealScriptFunctionCallableContext&, void* data)
    {
        try
        {
            if (!module_ok(STR("worldkey")) || !data) return;
            WkHook* hk = static_cast<WkHook*>(data);
            if (!hk->post_seen) { hk->post_seen = true; msc_log(STR("world key hook fired ") + std::wstring(hk->path) + STR(" post")); }
            if (hk->kind != 1 || g_wk_hooks[3].pre_seen) return;
            std::lock_guard<std::mutex> lk(g_wk_mx);
            if (g_wk.key.empty() || g_wk.ready) return;
            wk_finalize(g_wk, "");
            g_wk_chg = GetTickCount64();
            wk_publish_locked();
            msc_log(STR("world key ready by load post gen=") + std::to_wstring(g_wk.gen) + STR(" key=") + widen(g_wk.key));
        }
        catch (...) { module_disable(STR("worldkey"), STR("hook exception")); }
    }

    // WHAT: registers the pre-hooks that are not armed yet; true when all four are. Retry from the export / Lua start until true.
    bool worldkey_arm()
    {
        for (auto& hk : g_wk_hooks)
        {
            if (hk.armed) continue;
            try
            {
                UFunction* fn = UObjectGlobals::StaticFindObject<UFunction*>(nullptr, nullptr, hk.path);
                if (!fn) continue;
                std::wstring params;
                bool found = false;
                for (FProperty* p : fn->ForEachProperty())
                {
                    if (p == fn->GetReturnProperty()) continue;
                    params += p->GetName() + STR(":") + p->GetClass().GetFName().ToString() + STR(" ");
                    if (!found && p->GetClass().GetFName().ToString() == STR("StrProperty")) { hk.off = static_cast<size_t>(p->GetOffset_Internal()); hk.has_off = true; found = true; }
                }
                UObjectGlobals::RegisterHook(hk.path, wk_hook_pre, wk_hook_post, &hk);
                hk.armed = true;
                msc_log(STR("world key hook armed ") + std::wstring(hk.path) + STR(" params: ") + params + (hk.has_off ? STR("(slot = first StrProperty)") : STR("(no string param)")));
            }
            catch (...) { msc_log(STR("world key hook failed ") + std::wstring(hk.path)); }
        }
        for (auto& hk : g_wk_hooks) if (!hk.armed) return false;
        return true;
    }

    // WHAT: export body. Returns key length (snprintf style: buf gets at most cap-1 chars + NUL), -1 unknown.
    int worldkey_read(char* buf, int cap, int* gen, int* ready)
    {
        worldkey_arm();
        std::lock_guard<std::mutex> lk(g_wk_mx);
        if (g_wk.key.empty())
        {
            int mode = -1;
            const std::string s = wk_loading_slot(mode);   // fallback, hooks have not told us yet (hot reload)
            if (mode == 0) wk_new_game(g_wk);
            else if (mode > 0 && !s.empty()) { wk_load_begin(g_wk, s); wk_finalize(g_wk, ""); }
            if (!g_wk.key.empty()) { g_wk_chg = GetTickCount64(); wk_publish_locked(); }
        }
        else if (!g_wk.ready && GetTickCount64() - g_wk_chg >= 15000)
        {
            // safety net: stuck at ready=0 for 15 s with no change, and the game says a world is loaded (LoadingMode > 0)
            int mode = -1;
            wk_loading_slot(mode);
            if (mode > 0) { wk_finalize(g_wk, ""); g_wk_chg = GetTickCount64(); wk_publish_locked(); msc_log(STR("world key ready by fallback gen=") + std::to_wstring(g_wk.gen) + STR(" key=") + widen(g_wk.key)); }
        }
        if (g_wk.key.empty()) return -1;
        if (gen) *gen = g_wk.gen;
        if (ready) *ready = g_wk.ready;
        if (buf && cap > 0)
        {
            const size_t n = std::min(g_wk.key.size(), static_cast<size_t>(cap - 1));
            std::memcpy(buf, g_wk.key.data(), n);
            buf[n] = 0;
        }
        return static_cast<int>(g_wk.key.size());
    }
}
