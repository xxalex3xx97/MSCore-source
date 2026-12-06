// FILE: cpp/MSCore/msc_ghostdock.hpp
// WHAT: heals "ghost-docked" ships: ship DockID>0 but no live Dock object with that id, Dock prop not alive, not undocking. Heal = detach the ship actor
//       from its station attach parent (K2_DetachFromActor KeepWorld x3, verified) and set DockID 0. Also a bounded self-heal over listed ships.
// WHY: the game save/load restores a stale DockID and leaves the actor attached to a station actor; both must be cleared (DockID alone does not free the ship).
// SAFETY: every raw access under seh_run; a fault turns module 'ghostdock' off. Kill switch: Mods\MSCore\ship_ghost_dock_off.txt. A really docked ship (live Dock) is never touched.
// CAPS: module 'ghostdock' (ghostdock_resolve in the caps_once block of dllmain.cpp).
// USED BY: dllmain.cpp (check_one "ghostdock", MSCore_heal_ship_dock, ghost_tick (Lua tick native)).
// DEPENDS ON: msc_cmd.hpp, msc_ue.hpp, msc_caps.hpp, msc_flight.hpp (flight_ship), msc_api.hpp (MsScanRow).
#pragma once
#include <atomic>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "msc_ghostdock_logic.hpp"

namespace
{
    std::atomic<bool> g_gd_off{false};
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

    // 1 healed, 0 clean, -1 ship gone/fault, -3 docks not loaded, -4 detach fn missing, -5 detach did not clear parent, -6 ship actor not loaded (retry), -7 needed prop/function unreadable (fail closed), -8 detach rule param missing
    int gd_heal_one(int sid, const std::set<int>& ids, bool assume_loaded, std::wstring& msg)
    {
        msg.clear();
        UObject* ship = flight_ship(sid);
        if (!ship) { msg = STR("ship not found"); return -1; }
        int r = -1;
        if (!seh_run([&] {
            int32_t did = 0, exit_t = 0;
            if (!get_int_prop(ship, STR("DockID"), did)) { r = -7; msg = STR("DockID unreadable"); return; }
            if (did <= 0) { r = 0; return; }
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
        static std::set<int> done; static std::map<int, std::pair<int, ULONGLONG>> retry; static ULONGLONG next = 0, ready_at = 0;
        static GdStable stab;
        if (!ready) { done.clear(); retry.clear(); ready_at = 0; next = 0; stab = GdStable{}; return; }
        if (!ghostdock_enabled()) return;
        const ULONGLONG now = GetTickCount64();
        if (!ready_at) ready_at = now;
        if (now < next) return;
        next = now + 5000;
        std::vector<int> todo;
        for (const MsScanRow& r : scan_rows(0, 5000, std::string(), 0, false))
            if (r.id > 0 && r.dock_id > 0 && !done.count(r.id) && now >= retry[r.id].second) todo.push_back(r.id);
        if (todo.empty()) return;
        if (todo.size() > 8) todo.resize(8);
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
