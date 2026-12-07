// FILE: cpp/MSCore/msc_ghostdock.hpp
// WHAT: heals "ghost-docked" ships: ship DockID>0 but no live Dock object with that id, Dock prop not alive, not undocking. Heal = detach the ship actor
//       from its station attach parent (K2_DetachFromActor KeepWorld x3, verified) and set DockID 0. Also a bounded self-heal over listed ships.
//       Undocked-ghost path (DockID<=0, dead Dock, not undocking, actor attached): detach, then resync the actor to the sim position when > 50 m away (config key modules.ghost_resync, default on; marker ghost_resync_off.txt). Kill switch for all of it: modules.ghost_dock.
// WHY: the game save/load restores a stale DockID and leaves the actor attached to a station actor; both must be cleared (DockID alone does not free the ship).
// SAFETY: every raw access under seh_run; a fault turns module 'ghostdock' off. Kill switch: Mods\MSCore\ship_ghost_dock_off.txt. A really docked ship (live Dock) is never touched.
// CAPS: module 'ghostdock' (ghostdock_resolve in the caps_once block of dllmain.cpp).
// USED BY: dllmain.cpp (check_one "ghostdock", MSCore_heal_ship_dock, ghost_tick (Lua tick native)).
// DEPENDS ON: msc_cmd.hpp, msc_ue.hpp, msc_caps.hpp, msc_flight.hpp (flight_ship), msc_api.hpp (MsScanRow).
#pragma once
#include <algorithm>
#include <atomic>
#include <cwchar>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "msc_ghostdock_logic.hpp"

namespace
{
    std::atomic<bool> g_gd_off{false};
    std::atomic<bool> g_gr_off{false};   // config.json modules.ghost_resync=false (marker ghost_resync_off.txt)
    void ghostdock_resolve() { static bool done = false; if (done) return; done = true; caps_add("ghostdock", true, ""); }
    bool ghostdock_enabled() { return !g_gd_off.load() && module_ok(STR("ghostdock")); }

    // ids of all live Dock objects; false on fault
    bool gd_dock_ids(std::set<int>& ids)
    {
        static std::set<int> cache; static ULONGLONG at = 0;   // 1 s cache, game thread only
        const ULONGLONG now = GetTickCount64();
        if (at && now - at < 1000) { ids = cache; return true; }
        std::vector<UObject*> v;
        if (!seh_run([&] { UObjectGlobals::FindAllOf(STR("Dock"), v); })) return false;
        for (UObject* o : v) { int id = -1; seh_run([&] { if (alive(o)) id = obj_id(o); }); if (id > 0) ids.insert(id); }
        cache = ids; at = now;
        return true;
    }

    // calls a no-arg function returning an object; nullptr when missing
    UObject* gd_obj_call(UObject* o, const TCHAR* fname)
    {
        UFunction* f = o->GetFunctionByNameInChain(fname);
        FProperty* rp = f ? f->GetReturnProperty() : nullptr;
        if (!rp || !CastField<FObjectProperty>(rp)) return nullptr;
        std::vector<uint8_t> buf(f->GetParmsSize() + 16, 0);
        o->ProcessEvent(f, buf.data());
        return *reinterpret_cast<UObject**>(buf.data() + rp->GetOffset_Internal());
    }

    // K2_SetActorLocation(NewLocation = p uu, bSweep = false, bTeleport = true). false with why when the function or a param is missing.
    bool gd_set_actor_loc(UObject* actor, const double p[3], std::wstring& why)
    {
        UFunction* f = actor->GetFunctionByNameInChain(STR("K2_SetActorLocation"));
        if (!f) { why = STR("K2_SetActorLocation missing"); return false; }
        FProperty* np = nullptr;
        if (!prm(f, STR("NewLocation"), np) || !CastField<FStructProperty>(np)) { why = STR("NewLocation param missing"); return false; }
        std::vector<uint8_t> buf(f->GetParmsSize() + 16, 0);
        uint8_t* base = buf.data() + np->GetOffset_Internal();
        UStruct* st = CastField<FStructProperty>(np)->GetStruct();
        static const TCHAR* names[3] = {STR("X"), STR("Y"), STR("Z")};
        for (int i = 0; i < 3; ++i)
        {
            FProperty* fp = st ? st->FindProperty(FName(names[i], FNAME_Add)) : nullptr;
            if (!fp) { why = STR("no X/Y/Z field"); return false; }
            uint8_t* d = base + fp->GetOffset_Internal();
            if (CastField<FFloatProperty>(fp)) *reinterpret_cast<float*>(d) = static_cast<float>(p[i]);
            else if (CastField<FDoubleProperty>(fp)) *reinterpret_cast<double*>(d) = p[i];
            else { why = STR("not float/double"); return false; }
        }
        const uint8_t zero = 0, one = 1;
        if (!put_prop(f, buf, STR("bSweep"), &zero, 1) || !put_prop(f, buf, STR("bTeleport"), &one, 1)) { why = STR("bSweep/bTeleport param missing"); return false; }
        actor->ProcessEvent(f, buf.data());
        return true;
    }

    // DockID <= 0 case (called inside gd_heal_one's seh_run; no nested seh_run). 1 healed, 0 clean, -5 detach did not clear parent, -6 actor not loaded, -7 read/fn missing (fail closed, nothing written), -8 detach rule param missing, -9 resync move failed.
    // Order: all reads first (fail closed), then detach, then move the actor to the sim position when it is > GD_RESYNC_M away and resync is on.
    int gd_heal_unsynced(UObject* ship, int sid, std::wstring& msg)
    {
        int32_t exit_t = 0;
        if (!get_int_prop(ship, STR("AutopilotExitDockTimer"), exit_t)) { msg = STR("AutopilotExitDockTimer unreadable"); return -7; }
        FProperty* dp = ship->GetPropertyByNameInChain(STR("Dock"));
        if (!dp || !CastField<FObjectProperty>(dp)) { msg = STR("Dock prop unreadable"); return -7; }
        const bool dock_alive = alive(get_obj_prop(ship, STR("Dock")));
        if (dock_alive || exit_t > 0) return 0;
        UObject* actor = get_obj_prop(ship, STR("Actor"));
        if (!alive(actor)) { msg = STR("ship actor not loaded"); return -6; }
        if (!actor->GetFunctionByNameInChain(STR("GetAttachParentActor"))) { msg = STR("GetAttachParentActor missing"); return -7; }
        UObject* parent = gd_obj_call(actor, STR("GetAttachParentActor"));
        if (gd_decide_b(GdBIn{ 0, dock_alive, exit_t > 0, alive(parent) }) == GDB_CLEAN) return 0;
        const std::wstring pn = std::wstring(parent->GetName());
        const bool rs = !g_gr_off.load();
        double sim[3] = {0, 0, 0}, a0[3] = {0, 0, 0};
        std::wstring why;
        if (rs)
        {
            int64_t ch[3] = {0, 0, 0}; double lr[3] = {0, 0, 0};
            if (!get_chunk(ship, ch) || !flight_loc(ship, lr)) { msg = STR("sim position unreadable"); return -7; }
            const long long chl[3] = {ch[0], ch[1], ch[2]};
            gd_sim_uu(chl, lr, sim);
            if (!flight_actor_loc(actor, a0, why)) { msg = STR("actor location unreadable: ") + why; return -7; }
            if (!actor->GetFunctionByNameInChain(STR("K2_SetActorLocation"))) { msg = STR("K2_SetActorLocation missing"); return -7; }
        }
        UFunction* f = actor->GetFunctionByNameInChain(STR("K2_DetachFromActor"));
        if (!f) { msg = STR("K2_DetachFromActor missing"); return -7; }
        std::vector<uint8_t> buf(f->GetParmsSize() + 16, 0);
        const uint8_t one = 1;
        if (!(put_prop(f, buf, STR("LocationRule"), &one, 1) && put_prop(f, buf, STR("RotationRule"), &one, 1) && put_prop(f, buf, STR("ScaleRule"), &one, 1))) { msg = STR("detach rule param missing"); return -8; }
        actor->ProcessEvent(f, buf.data());
        if (alive(gd_obj_call(actor, STR("GetAttachParentActor")))) { msg = STR("detach did not clear parent"); return -5; }
        double dpre = -1.0, d0 = -1.0, d1 = -1.0;
        bool moved = false;
        if (rs)
        {
            double a1[3] = {0, 0, 0};
            dpre = gd_dist_m(sim, a0);
            if (!flight_actor_loc(actor, a1, why)) { msg = STR("actor location unreadable after detach: ") + why; return -7; }
            d0 = gd_dist_m(sim, a1);
            d1 = d0;
            if (gd_resync_needed(true, d0))
            {
                if (!gd_set_actor_loc(actor, sim, why)) { msg = STR("resync failed: ") + why; return -9; }
                double a2[3] = {0, 0, 0};
                if (!flight_actor_loc(actor, a2, why)) { msg = STR("actor location unreadable after resync: ") + why; return -9; }
                d1 = gd_dist_m(sim, a2);
                moved = true;
            }
        }
        wchar_t b[360];
        swprintf_s(b, 360, L"ghost-dock detach+resync ship=%d parent=%ls resync=%ls dist_attached_m=%.1f dist_after_detach_m=%.1f dist_after_resync_m=%.1f moved=%d",
                   sid, pn.c_str(), rs ? L"on" : L"off", dpre, d0, d1, moved ? 1 : 0);
        msg = b;
        msc_log(msg);
        return 1;
    }

    // 1 healed, 0 clean, -1 ship gone/fault, -3 docks not loaded, -4 detach fn missing, -5 detach did not clear parent, -6 ship actor not loaded (retry), -7 needed prop/function unreadable (fail closed), -8 detach rule param missing, -9 resync move failed (undocked-ghost path)
    int gd_heal_one(int sid, const std::set<int>& ids, bool assume_loaded, std::wstring& msg)
    {
        msg.clear();
        UObject* ship = flight_ship(sid);
        if (!ship) { msg = STR("ship not found"); return -1; }
        int r = -1;
        if (!seh_run([&] {
            int32_t did = 0, exit_t = 0;
            if (!get_int_prop(ship, STR("DockID"), did)) { r = -7; msg = STR("DockID unreadable"); return; }
            if (did <= 0) { r = gd_heal_unsynced(ship, sid, msg); return; }
            if (!get_int_prop(ship, STR("AutopilotExitDockTimer"), exit_t)) { r = -7; msg = STR("AutopilotExitDockTimer unreadable"); return; }
            FProperty* dp = ship->GetPropertyByNameInChain(STR("Dock"));
            if (!dp || !CastField<FObjectProperty>(dp)) { r = -7; msg = STR("Dock prop unreadable"); return; }
            UObject* actor = get_obj_prop(ship, STR("Actor"));
            if (!alive(actor)) { r = -6; msg = STR("ship actor not loaded"); return; }
            if (!actor->GetFunctionByNameInChain(STR("GetAttachParentActor"))) { r = -7; msg = STR("GetAttachParentActor missing"); return; }
            UObject* parent = gd_obj_call(actor, STR("GetAttachParentActor"));
            GdIn in{ did, !ids.empty() || assume_loaded,ids.count(did) > 0, alive(get_obj_prop(ship, STR("Dock"))), exit_t > 0, alive(parent) };
            const int v = gd_decide(in);
            if (v == GD_NOT_READY) { r = -3; msg = STR("docks not loaded"); return; }
            if (v == GD_CLEAN) { r = 0; return; }
            const std::wstring pn = alive(parent) ? std::wstring(parent->GetName()) : std::wstring(STR("none"));
            if (v == GD_GHOST_DETACH)
            {
                UFunction* f = actor->GetFunctionByNameInChain(STR("K2_DetachFromActor"));
                if (!f) { r = -4; msg = STR("K2_DetachFromActor missing"); return; }
                std::vector<uint8_t> buf(f->GetParmsSize() + 16, 0);
                const uint8_t one = 1;
                if (!(put_prop(f, buf, STR("LocationRule"), &one, 1) && put_prop(f, buf, STR("RotationRule"), &one, 1) && put_prop(f, buf, STR("ScaleRule"), &one, 1)))
                { r = -8; msg = STR("detach rule param missing"); return; }
                actor->ProcessEvent(f, buf.data());
                if (alive(gd_obj_call(actor, STR("GetAttachParentActor")))) { r = -5; msg = STR("detach did not clear parent"); return; }
            }
            if (!set_int_prop(ship, STR("DockID"), 0)) { r = -7; msg = STR("DockID set failed"); return; }
            r = 1;
            msg = STR("ghost-dock healed ship=") + std::to_wstring(sid) + STR(" dockid=") + std::to_wstring(did) + STR(" parent=") + pn;
            msc_log(msg);
        })) { module_disable(STR("ghostdock"), STR("heal fault")); msg = STR("ghostdock faulted"); return -1; }
        return r;
    }

    // self-heal, game thread only (Lua tick via MSCoreNative_ghost_tick). ready = controller and player live; not ready resets all state (world/save change).
    // done only for healed/clean ships; failures retry with backoff (10/20/40/80 s), 5th failure logs once and gives up. No dock objects for 120 s after ready = save has no docks.
    void ghost_tick(bool ready)
    {
        static std::set<int> done, doneB; static std::map<int, std::pair<int, ULONGLONG>> retry, retryB; static ULONGLONG next = 0, ready_at = 0;
        static size_t curB = 0;
        static GdStable stab;
        if (!ready) { done.clear(); doneB.clear(); retry.clear(); retryB.clear(); ready_at = 0; next = 0; curB = 0; stab = GdStable{}; return; }
        if (!ghostdock_enabled()) return;
        const ULONGLONG now = GetTickCount64();
        if (!ready_at) ready_at = now;
        if (now < next) return;
        next = now + 5000;
        std::vector<int> todo, candB;   // todo = DockID > 0 ships (once each), candB = undocked ships (rechecked, rotating)
        for (const MsScanRow& r : scan_rows(0, 5000, std::string(), 0, false))
        {
            if (r.id <= 0) continue;
            if (r.dock_id > 0) { if (!done.count(r.id) && now >= retry[r.id].second) todo.push_back(r.id); }
            else { const auto bi = retryB.find(r.id); if (!doneB.count(r.id) && (bi == retryB.end() || now >= bi->second.second)) candB.push_back(r.id); }
        }
        if (todo.size() > 8) todo.resize(8);
        if (candB.size() > 8) { std::rotate(candB.begin(), candB.begin() + static_cast<std::ptrdiff_t>(curB % candB.size()), candB.end()); curB += 8; candB.resize(8); }
        if (todo.empty() && candB.empty()) return;
        std::set<int> ids;
        if (!gd_dock_ids(ids)) { module_disable(STR("ghostdock"), STR("dock list fault")); return; }
        const bool assume = now - ready_at >= 120000;
        if (!gd_stable_step(stab, ids, now, assume)) return;
        for (int sid : todo)
        {
            std::wstring m; const int r = gd_heal_one(sid, ids, assume, m);
            if (r == -3) return;
            if (r >= 0) { done.insert(sid); retry.erase(sid); continue; }
            auto& t = retry[sid];
            if (++t.first >= 5) { done.insert(sid); msc_log(STR("ghost-dock gave up (fail) ship=") + std::to_wstring(sid) + STR(": ") + m); }
            else t.second = now + 5000ULL * (1ULL << t.first);
        }
        for (int sid : candB)
        {
            std::wstring m; const int r = gd_heal_one(sid, ids, assume, m);
            if (r == 0) { retryB.erase(sid); continue; }
            if (r == 1) { retryB[sid] = { 0, now + 60000ULL }; continue; }              // healed: look again in 60 s
            if (r == -6 || r == -1) { retryB[sid] = { 0, now + 30000ULL }; continue; }  // actor not loaded / ship gone: not a failure
            auto& t = retryB[sid];
            if (++t.first >= 5) { doneB.insert(sid); msc_log(STR("ghost-dock gave up (fail) ship=") + std::to_wstring(sid) + STR(": ") + m); }
            else t.second = now + 5000ULL * (1ULL << t.first);
        }
    }

    bool ghostdock_selftest(std::string& detail)
    {
        UObject* ship = first_of(STR("DMSPlayerShipObject"));
        if (!alive(ship)) { detail = "SKIP no ships"; return false; }
        int32_t did = 0;
        if (!get_int_prop(ship, STR("DockID"), did)) { detail = "DockID unreadable"; return false; }
        int32_t et = 0;
        if (!get_int_prop(ship, STR("AutopilotExitDockTimer"), et)) { detail = "AutopilotExitDockTimer unreadable"; return false; }
        if (!ship->GetPropertyByNameInChain(STR("Dock"))) { detail = "Dock prop missing"; return false; }
        UObject* actor = get_obj_prop(ship, STR("Actor"));
        if (!alive(actor)) { detail = "SKIP ship actor not loaded"; return false; }
        if (!actor->GetFunctionByNameInChain(STR("K2_DetachFromActor")) || !actor->GetFunctionByNameInChain(STR("GetAttachParentActor")))
        { detail = "detach functions missing"; return false; }
        detail = "DockID, Dock, Actor, detach functions found";
        return true;
    }
}
