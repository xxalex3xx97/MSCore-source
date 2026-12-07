// FILE: cpp/MSCore/msc_jumpcancel.hpp
// WHAT: clears an armed jump target of a ship with the game's own command: ShipTeleportInput (type id 51) with bClearTarget=true, bSetTarget=false.
//       Location / quat / chunk / system = the ship's CURRENT values, so the command cannot move the ship.
// WHY: an armed jump target freezes the throttle (game docs navigation-and-saves.md 165/347). CancelJumpTarget is the game's own way out.
// SAFETY: the send runs under seh_run; a fault turns module 'jumpcancel' off (kill switch). selftest is read-only and runs once on first use:
//         class, CDO, bClearTarget + bSetTarget properties, a CreateInput* factory. Mismatch -> module off, nothing sent. Fail closed.
// CAPS: module 'jumpcancel' (jumpcancel_resolve registers it). Kill switch: config.json modules.jump_cancel / jump_cancel_off.txt.
// USED BY: MSCore_jump_cancel export (dllmain.cpp) and the Lua MSCoreNative_jump_cancel.
// DEPENDS ON: msc_warp.hpp (warp_send), msc_flight.hpp (flight_ship, flight_loc), msc_warp.hpp (get_chunk, sys_id), msc_cmd.hpp (alive, seh_run),
//             msc_caps.hpp (caps_add, module_ok, module_disable), msc_ue.hpp (msc_log, widen).
// UNVERIFIED (live): that bClearTarget clears the armed target in game and the ship then charges/moves; next live test must show it.
#pragma once
#include <atomic>
#include <string>
#include <vector>

namespace
{
    std::atomic<bool> g_jc_off{false};
    void jumpcancel_resolve() { static bool done = false; if (done) return; done = true; caps_add("jumpcancel", true, ""); }
    bool jumpcancel_enabled() { return !g_jc_off.load() && module_ok(STR("jumpcancel")); }

    // read-only selftest: command class, CDO, both bool properties, a CreateInput* factory. Sends nothing.
    bool jumpcancel_selftest(std::string& detail)
    {
        UClass* c = UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, STR("/Script/MainSequence.ShipTeleportInput"));
        if (!c) { detail = "ShipTeleportInput not found"; return false; }
        UObject* cdo = c->GetClassDefaultObject();
        if (!alive(cdo)) { detail = "no class default object"; return false; }
        if (!cdo->GetPropertyByNameInChain(STR("bClearTarget")) || !cdo->GetPropertyByNameInChain(STR("bSetTarget"))) { detail = "bClearTarget or bSetTarget missing"; return false; }
        for (UFunction* f : c->ForEachFunction())
            if (f->GetName().rfind(STR("CreateInput"), 0) == 0) { detail = "class, bClearTarget, bSetTarget, factory found"; return true; }
        detail = "CreateInput* not found";
        return false;
    }

    // clears the armed jump target of ship sid. false with err on failure (module off, ship gone, unreadable, fault).
    bool ship_jump_cancel(int sid, std::wstring& err)
    {
        if (sid <= 0) { err = STR("bad sid"); return false; }
        if (!jumpcancel_enabled()) { err = STR("jump_cancel module off"); return false; }
        UObject* ship = flight_ship(sid);
        if (!ship) { err = STR("ship not found"); return false; }
        static bool checked = false;   // lazy selftest on first use: a changed game turns the module off, nothing is sent
        if (!checked)
        {
            std::string d; bool sok = false;
            if (!seh_run([&] { sok = jumpcancel_selftest(d); })) d = "selftest faulted";
            if (!sok) { module_disable(STR("jumpcancel"), widen(d)); msc_log(STR("COMPAT jump_cancel off: ") + widen(d)); err = STR("jump_cancel module off: ") + widen(d); return false; }
            checked = true;
        }
        bool ok = false;
        if (!seh_run([&] {
                int64_t ch[3] = {0, 0, 0}; double loc[3] = {0, 0, 0};
                if (!get_chunk(ship, ch) || !flight_loc(ship, loc)) { err = STR("ship position unreadable"); return; }
                const int sys = sys_id(ship);
                if (sys <= 0) { err = STR("solar system unreadable"); return; }
                const int64_t arr[3] = {static_cast<int64_t>(loc[0]), static_cast<int64_t>(loc[1]), static_cast<int64_t>(loc[2])};
                ok = warp_send(sid, sys, ch, arr, false, err, false, true);
            }))
        { err = STR("jump_cancel faulted"); module_disable(STR("jumpcancel"), STR("jump_cancel fault")); return false; }
        if (ok) msc_log(STR("JUMPCANCEL sent ship=") + std::to_wstring(sid));
        return ok;
    }
}
