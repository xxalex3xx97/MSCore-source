// FILE: cpp/MSCore/msc_memwatch.hpp
// LOG LINES: MEM, MEM GC run, MEM GC after, LEAK top (+ LEAK #i), memprof ON. Kill files: Mods\MSCore\memwatch_off.txt, memprof_off.txt.
// PHASE 2 memprof: swaps Malloc/Realloc/Free in the FMalloc vtable, samples allocations (1-in-64 small, all >=64 KB) with call stacks, logs top growing call sites every 60 s.
// CAVEAT: only allocations through the GMalloc vtable are seen; if 'tracked' in the LEAK line stays near 0 the allocator path differs.
// WHAT: memwatch module (default ON), phase 1: logs a MEM line every 30 s (private/working set, UObject count, rock table size, Lua KB) and tells Lua when a GC is due.
// WHY: the game's memory grows over long sessions; a GC when private bytes pass a limit or grow too fast keeps it down. MSCore has no native tick, so Lua (tick 250 ms) drives it.
// FLOW: Lua memwatch_tick(luaKB, worldReady) -> 1 when a GC is due -> Lua runs collectgarbage + engine GC -> memwatch_gc_done(luaKB_after, how). Rule: msc_memwatch_logic.hpp.
// SAFETY: off when Mods\MSCore\memwatch_off.txt exists (g_mw_off). Raw reads under seh_run; an exception turns module 'memwatch' off. Writes nothing in the game.
// CAPS: module 'memwatch' (memwatch_resolve). Kill switch: module_disable("memwatch").
// USED BY: dllmain.cpp (memwatch_resolve, check_one "memwatch", MSCoreNative_memwatch_tick / _gc_done). Test: tests/test_memwatch_logic.cpp.
// DEPENDS ON: msc_memwatch_logic.hpp, msc_rockreg.hpp (rr_st), msc_caps.hpp, msc_cmd.hpp (seh_run), msc_ue.hpp (widen, msc_log).
#pragma once
#include <atomic>
#include <string>
#include <mutex>
#include <unordered_map>
#include <psapi.h>
#include "msc_memwatch_logic.hpp"
#pragma comment(lib, "psapi.lib")

namespace
{
    std::atomic<bool> g_mw_off{false};        // marker Mods\MSCore\memwatch_off.txt (default ON)

    struct MwState
    {
        ULONGLONG t_line = 0, t_gc = 0, t_after = 0;
        uint64_t base = 0, before = 0;
        double lua_before = 0;
        bool never_gc = true, pending = false;
    };
    MwState g_mw;

    void memwatch_resolve() { static bool done = false; if (done) return; done = true; caps_add("memwatch", true, ""); caps_add("memprof", true, ""); }

    bool mw_mem(uint64_t& priv, uint64_t& ws)
    {
        PROCESS_MEMORY_COUNTERS_EX pc{};
        pc.cb = sizeof(pc);
        if (!GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pc), sizeof(pc))) return false;
        priv = pc.PrivateUsage;
        ws = pc.WorkingSetSize;
        return true;
    }

    int mw_uobj()
    {
        int n = -1;
        if (!seh_run([&] { n = static_cast<int>(UObjectArray::GetNumElements()); })) return -1;
        return n;
    }

    int64_t mw_rocks()
    {
        int64_t n = -1;
        if (!module_ok(STR("rockreg"))) return -1;
        if (!seh_run([&] { n = static_cast<int64_t>(rr_st().tab.rocks.size()); })) return -1;
        return n;
    }

    std::wstring mw_mb(uint64_t b) { return widen(std::to_string(b >> 20)) + STR("MB"); }
    std::wstring mw_num(double d) { return widen(std::to_string(static_cast<long long>(d))); }

    // ================= memprof (phase 2): sampling allocator profiler =================
    std::atomic<bool> g_mp_off{false}, g_mp_on{false};   // marker memprof_off.txt (default ON)
    constexpr uint32_t MP_N = 64, MP_DEPTH = 8;
    constexpr size_t MP_BIG = 64 * 1024;
    constexpr ULONGLONG MP_REPORT_MS = 60000;
    struct MpSample { uint64_t key, bytes; };
    // leaked on purpose: the allocator hooks outlive static destructors (other threads can still free at exit)
    std::mutex& g_mp_mx = *new std::mutex;
    std::unordered_map<uint64_t, MpSample>& g_mp_live = *new std::unordered_map<uint64_t, MpSample>;
    std::unordered_map<uint64_t, MpRow>& g_mp_rows = *new std::unordered_map<uint64_t, MpRow>;
    std::atomic<uint8_t> g_mp_bloom[1u << 24];
    thread_local uint32_t t_mp_cnt = 0;
    thread_local bool t_mp_busy = false;
    typedef void* (*MpMalloc_t)(RC::Unreal::FMalloc*, SIZE_T, uint32_t);
    typedef void* (*MpRealloc_t)(RC::Unreal::FMalloc*, void*, SIZE_T, uint32_t);
    typedef void (*MpFree_t)(RC::Unreal::FMalloc*, void*);
    MpMalloc_t o_malloc = nullptr;
    MpRealloc_t o_realloc = nullptr;
    MpFree_t o_free = nullptr;

    void mp_untrack_impl(void* pv)
    {
        const uint64_t p = reinterpret_cast<uint64_t>(pv);
        if (!p || g_mp_bloom[mp_idx(p)].load(std::memory_order_relaxed) == 0) return;
        std::lock_guard<std::mutex> lk(g_mp_mx);
        auto it = g_mp_live.find(p);
        if (it == g_mp_live.end()) return;
        auto r = g_mp_rows.find(it->second.key);
        if (r != g_mp_rows.end())
        {
            r->second.live = r->second.live > it->second.bytes ? r->second.live - it->second.bytes : 0;
            if (r->second.cnt) --r->second.cnt;
        }
        g_mp_bloom[mp_idx(p)].fetch_sub(1, std::memory_order_relaxed);
        g_mp_live.erase(it);
    }

    // POD only: __try cannot live in a function with C++ objects.
    int mp_capture(void** fr)
    {
        __try { return static_cast<int>(RtlCaptureStackBackTrace(2, MP_DEPTH, fr, nullptr)); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
    }

    struct MpBusy { MpBusy() { t_mp_busy = true; } ~MpBusy() { t_mp_busy = false; } };

    void mp_track_impl(void* pv, SIZE_T n)
    {
        if (!pv || t_mp_busy) return;
        if (!(n >= MP_BIG || (++t_mp_cnt % MP_N) == 0)) return;
        MpBusy busy;
        const uint64_t weight = n >= MP_BIG ? 1 : MP_N;
        void* fr[MP_DEPTH] = {};
        const int nf = mp_capture(fr);
        if (nf <= 0) return;
        uint64_t key = 0xcbf29ce484222325ULL;
        for (int i = 0; i < nf && i < 4; ++i) { key ^= reinterpret_cast<uint64_t>(fr[i]); key *= 0x100000001b3ULL; }
        const uint64_t p = reinterpret_cast<uint64_t>(pv);
        std::lock_guard<std::mutex> lk(g_mp_mx);
        auto ins = g_mp_rows.try_emplace(key);
        MpRow& row = ins.first->second;
        if (ins.second)
        {
            row.key = key; row.live = row.prev = row.cnt = 0;
            for (int i = 0; i < 8; ++i) row.rva[i] = i < nf ? reinterpret_cast<uint64_t>(fr[i]) : 0;
        }
        row.live += n * weight;
        row.cnt += 1;
        g_mp_live[p] = { key, n * weight };
        g_mp_bloom[mp_idx(p)].fetch_add(1, std::memory_order_relaxed);
    }

    // bad_alloc must never escape through the game allocator: switch the profiler off instead
    void mp_untrack(void* pv) { try { mp_untrack_impl(pv); } catch (...) { g_mp_on.store(false); } }
    void mp_track(void* pv, SIZE_T n) { try { mp_track_impl(pv, n); } catch (...) { g_mp_on.store(false); } }

    void* mp_malloc(RC::Unreal::FMalloc* self, SIZE_T n, uint32_t al)
    {
        void* r = o_malloc(self, n, al);
        if (g_mp_on.load(std::memory_order_relaxed)) mp_track(r, n);
        return r;
    }
    void* mp_realloc(RC::Unreal::FMalloc* self, void* old, SIZE_T n, uint32_t al)
    {
        const bool on = g_mp_on.load(std::memory_order_relaxed);
        if (on) mp_untrack(old);
        void* r = o_realloc(self, old, n, al);
        if (on && n) mp_track(r, n);
        return r;
    }
    void mp_free(RC::Unreal::FMalloc* self, void* p)
    {
        if (g_mp_on.load(std::memory_order_relaxed)) mp_untrack(p);
        o_free(self, p);
    }

    // POD only. Swaps the 3 vtable slots; false on fault.
    bool mp_swap(void** slots[3], void* hooks[3])
    {
        __try
        {
            for (int i = 0; i < 3; ++i)
            {
                DWORD old = 0;
                if (!VirtualProtect(slots[i], sizeof(void*), PAGE_READWRITE, &old)) return false;
                InterlockedExchangePointer(slots[i], hooks[i]);
                DWORD tmp = 0;
                VirtualProtect(slots[i], sizeof(void*), old, &tmp);
                FlushInstructionCache(GetCurrentProcess(), slots[i], sizeof(void*));
            }
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    // POD only. slot value must be committed image memory.
    bool mp_slot_ok(void** slot)
    {
        __try
        {
            void* v = *slot;
            if (!v) return false;
            MEMORY_BASIC_INFORMATION mbi{};
            return VirtualQuery(v, &mbi, sizeof(mbi)) && mbi.State == MEM_COMMIT && mbi.Type == MEM_IMAGE;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    // POD only. slotsOut[i] = &vtable[off[i]].
    bool mp_vt(void* obj, void** slotsOut, const uint32_t off[3])
    {
        __try
        {
            uint8_t* vt = *reinterpret_cast<uint8_t**>(obj);
            if (!vt) return false;
            for (int i = 0; i < 3; ++i) slotsOut[i] = vt + off[i];
            return true;
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    bool mp_install(std::string& why)
    {
        if (!RC::Unreal::GMalloc || !*RC::Unreal::GMalloc) { why = "GMalloc not found"; return false; }
        static const char* const names[3] = { "Malloc", "Realloc", "Free" };
        uint32_t off[3] = {};
        for (int i = 0; i < 3; ++i)
        {
            try
            {
                const auto key = i == 0 ? STR("Malloc") : i == 1 ? STR("Realloc") : STR("Free");
                auto it = RC::Unreal::FMalloc::VTableLayoutMap.find(key);
                if (it == RC::Unreal::FMalloc::VTableLayoutMap.end()) { why = std::string("FMalloc layout key missing: ") + names[i]; return false; }
                off[i] = it->second;
            }
            catch (...) { why = "FMalloc layout lookup threw"; return false; }
        }
        void* sl[3] = {};
        if (!mp_vt(*RC::Unreal::GMalloc, sl, off)) { why = "FMalloc vtable unreadable"; return false; }
        void** slots[3] = { static_cast<void**>(sl[0]), static_cast<void**>(sl[1]), static_cast<void**>(sl[2]) };
        for (int i = 0; i < 3; ++i) if (!mp_slot_ok(slots[i])) { why = std::string("FMalloc vtable slot invalid: ") + names[i]; return false; }
        void* hooks[3] = { reinterpret_cast<void*>(&mp_malloc), reinterpret_cast<void*>(&mp_realloc), reinterpret_cast<void*>(&mp_free) };
        // originals must be set before the first hook can run
        o_malloc = reinterpret_cast<MpMalloc_t>(*slots[0]);
        o_realloc = reinterpret_cast<MpRealloc_t>(*slots[1]);
        o_free = reinterpret_cast<MpFree_t>(*slots[2]);
        if (!mp_swap(slots, hooks)) { why = "vtable write faulted"; return false; }
        g_mp_on.store(true);
        return true;
    }

    std::wstring mp_hex(uint64_t v) { char b[32]; snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v)); return widen(std::string(b)); }

    std::wstring mp_loc(uint64_t a)
    {
        HMODULE hm = nullptr;
        if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(a), &hm) || !hm)
            return STR("?+0x") + mp_hex(a);
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(hm, path, MAX_PATH);
        std::wstring nm(path);
        const size_t sl = nm.find_last_of(L"\\/");
        if (sl != std::wstring::npos) nm = nm.substr(sl + 1);
        return nm + STR("+0x") + mp_hex(a - reinterpret_cast<uint64_t>(hm));
    }

    // WHAT: every 60 s (called from memwatch_tick): log top growing call sites, then prev:=live.
    void mp_report()
    {
        if (!g_mp_on.load()) return;
        static ULONGLONG t_rep = 0;
        const ULONGLONG now = GetTickCount64();
        if (t_rep == 0) { t_rep = now; return; }
        if (now - t_rep < MP_REPORT_MS) return;
        t_rep = now;
        try
        {
            std::vector<MpRow> grow;
            size_t tracked = 0;
            {
                std::lock_guard<std::mutex> lk(g_mp_mx);
                std::vector<MpRow> v;
                v.reserve(g_mp_rows.size());
                for (auto& kv : g_mp_rows) v.push_back(kv.second);
                grow = mp_top_growth(v, 10);
                for (const MpRow& r : v) g_mp_rows[r.key].prev = r.prev;
                tracked = g_mp_live.size();
            }
            if (grow.empty()) return;
            msc_log(STR("LEAK top interval=60s tracked=") + widen(std::to_string(tracked)));
            int i = 0;
            for (const MpRow& r : grow)
            {
                std::wstring st;
                for (int f = 0; f < 6 && r.rva[f]; ++f) st += (f ? std::wstring(STR("<-")) : std::wstring()) + mp_loc(r.rva[f]);
                msc_log(STR("LEAK #") + widen(std::to_string(++i)) + STR(" grow=+") + mw_mb(r.live - r.prev) + STR(" live=") + mw_mb(r.live) +
                        STR(" n=") + widen(std::to_string(r.cnt)) + STR(" stack=") + st);
            }
        }
        catch (...) { g_mp_on.store(false); module_disable(STR("memprof"), STR("exception")); }
    }

    bool memprof_selftest(std::string& detail)
    {
        if (!g_mp_on.load()) { detail = "SKIP memprof off"; return false; }
        try
        {
            RC::Unreal::FMalloc* m = *RC::Unreal::GMalloc;
            void* p = m->Malloc(70000, 16);
            if (!p) { detail = "Malloc returned null"; return false; }
            bool in1, in2;
            { std::lock_guard<std::mutex> lk(g_mp_mx); in1 = g_mp_live.count(reinterpret_cast<uint64_t>(p)) != 0; }
            m->Free(p);
            { std::lock_guard<std::mutex> lk(g_mp_mx); in2 = g_mp_live.count(reinterpret_cast<uint64_t>(p)) != 0; }
            if (!in1) { detail = "alloc not tracked"; return false; }
            if (in2) { detail = "free not untracked"; return false; }
            detail = "tracked alloc+free ok";
            return true;
        }
        catch (...) { detail = "memprof selftest exception"; return false; }
    }

    // WHAT: one Lua tick. RETURNS: 1 when a GC is due (Lua then runs it and calls memwatch_gc_done), else 0.
    int memwatch_tick(double lua_kb, bool world_ready)
    {
        if (g_mw_off.load() || !module_ok(STR("memwatch"))) return 0;
        try
        {
            mp_report();
            const ULONGLONG now = GetTickCount64();
            uint64_t priv = 0, ws = 0;
            if (!mw_mem(priv, ws)) return 0;
            if (g_mw.pending && now >= g_mw.t_after)
            {
                msc_log(STR("MEM GC after priv=") + mw_mb(priv) + STR(" (was ") + mw_mb(g_mw.before) + STR(")"));
                g_mw.base = priv;
                g_mw.pending = false;
            }
            if (now - g_mw.t_line >= MW_LINE_MS)
            {
                g_mw.t_line = now;
                if (g_mw.base == 0) g_mw.base = priv;
                msc_log(STR("MEM priv=") + mw_mb(priv) + STR(" ws=") + mw_mb(ws) + STR(" uobj=") + widen(std::to_string(mw_uobj())) +
                        STR(" rocks=") + widen(std::to_string(mw_rocks())) + STR(" luaKB=") + mw_num(lua_kb));
            }
            if (!world_ready) return 0;
            if (mw_gc_due(priv, g_mw.base, now, g_mw.t_gc, g_mw.never_gc))
            {
                g_mw.before = priv;
                g_mw.lua_before = lua_kb;
                return 1;
            }
            return 0;
        }
        catch (...) { module_disable(STR("memwatch"), STR("exception")); return 0; }
    }

    // WHAT: Lua ran the GC. how: 1 = KismetSystemLibrary CollectGarbage, 2 = console "obj gc", 0 = engine GC failed.
    void memwatch_gc_done(double lua_kb_after, int how)
    {
        g_mw.t_gc = GetTickCount64();
        g_mw.never_gc = false;
        g_mw.t_after = g_mw.t_gc + MW_AFTER_MS;
        g_mw.pending = true;
        msc_log(STR("MEM GC run how=") + widen(std::to_string(how)) + STR(" priv_before=") + mw_mb(g_mw.before) +
                STR(" luaKB ") + mw_num(g_mw.lua_before) + STR("->") + mw_num(lua_kb_after));
    }

    bool memwatch_selftest(std::string& detail)
    {
        uint64_t priv = 0, ws = 0;
        if (!mw_mem(priv, ws) || priv == 0) { detail = "GetProcessMemoryInfo failed"; return false; }
        detail = "priv=" + std::to_string(priv >> 20) + "MB uobj=" + std::to_string(mw_uobj()) + " rocks=" + std::to_string(mw_rocks());
        return true;
    }
}
