// FILE: cpp/MSCore/msc_invxfer.hpp
// WHAT: read-only inventory id discovery for the fleet self-test. Sends NOTHING.
//       ship_inv_ids: cargo id (ship.InventoryID), WarpDrive id (ship.WarpDrive.InventoryID), unit id (lowest-id BP_BPUnitStoreObj_01 container's Inventory), player id (DMSPlayerObject.Inventory). 0 = unknown.
//       inv_slots: non-empty slots of one live Inventory, text lines "slot\titem\tqty".
//       The moves themselves use MSCore_inv_move_to (existing InventoryInput path). No new write path. Never Inventory:AddItems.
// WHY: the self-test takes fuel from the unit and puts it back by real transfer; it needs the ids. Warp fuel only fits the WarpDrive inventory.
// SAFETY: every raw read runs under seh_run. A fault or a failed selftest turns module 'invxfer' off (fail closed, kill switch).
//         selftest is read-only, runs once on first use: DMSPlayerShipObject class with InventoryID and WarpDrive properties.
// CAPS: module 'invxfer' (invxfer_resolve registers it, default ON, acts only when called). Kill switch: module_disable('invxfer').
// USED BY: MSCore_ship_inv_ids and MSCore_inv_slots (dllmain.cpp); selfcheck 'ships.invxfer' (dllmain.cpp).
// DEPENDS ON: msc_station.hpp (read_inventory), msc_flight.hpp (flight_ship), msc_cmd.hpp (alive, seh_run, first_of),
//             msc_ue.hpp (obj_id, get_int_prop, get_obj_prop, widen, msc_log), msc_caps.hpp (caps_add, module_ok, module_disable).
// UNVERIFIED (live): every id above. Game was closed when this was written (2026-12-06). First live run: selfcheck ships.invxfer, then
//         MSCore_ship_inv_ids on the test ship (expect cargo id = ship.InventoryID, warpdrive id = 65330 for ship 65281), and check the unit id is 45002.
#pragma once
#include <string>
#include <vector>

namespace
{
    void invxfer_resolve() { static bool done = false; if (done) return; done = true; caps_add("invxfer", true, ""); }

    // read-only: the ship class exists and has InventoryID + WarpDrive. Sends nothing.
    bool invxfer_selftest(std::string& detail)
    {
        UClass* c = UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, STR("/Script/MainSequence.DMSPlayerShipObject"));
        if (!c) { detail = "DMSPlayerShipObject not found"; return false; }
        UObject* cdo = c->GetClassDefaultObject();
        if (!alive(cdo)) { detail = "no class default object"; return false; }
        if (!cdo->GetPropertyByNameInChain(STR("InventoryID")) || !cdo->GetPropertyByNameInChain(STR("WarpDrive"))) { detail = "InventoryID or WarpDrive missing"; return false; }
        detail = "DMSPlayerShipObject InventoryID + WarpDrive found";
        return true;
    }

    // lazy selftest on first export call. false = module turned off (nothing read).
    bool invxfer_check()
    {
        static bool checked = false;
        if (checked) return true;
        std::string d; bool ok = false;
        if (!seh_run([&] { ok = invxfer_selftest(d); })) d = "selftest faulted";
        if (!ok) { module_disable(STR("invxfer"), widen(d)); msc_log(STR("COMPAT invxfer off: ") + widen(d)); return false; }
        checked = true;
        return true;
    }

    // Inventory id of the Blueprint Unit container with the lowest save id (BP_BPUnitStoreObj_01). 0 when none.
    // ponytail: lowest id over the whole world; BPU find_unit matches the station when several units exist. Upgrade if two units show up live.
    int unit_inv_id()
    {
        std::vector<UObject*> v;
        UObjectGlobals::FindAllOf(STR("BP_BPUnitStoreObj_01_C"), v);
        UObject* best = nullptr;
        int bid = 0x7fffffff;
        for (UObject* c : v)
            if (c && alive(c) && obj_id(c) >= 0 && obj_id(c) < bid) { bid = obj_id(c); best = c; }
        UObject* inv = best ? get_obj_prop(best, STR("Inventory")) : nullptr;
        return inv && alive(inv) ? obj_id(inv) : 0;
    }

    // Inventory id of the local player object (DMSPlayerObject.Inventory). 0 when none.
    int player_inv_id()
    {
        UObject* p = first_of(STR("DMSPlayerObject"));
        UObject* inv = p ? get_obj_prop(p, STR("Inventory")) : nullptr;
        return inv && alive(inv) ? obj_id(inv) : 0;
    }

    // out[4] = cargo, warpdrive, unit, player inventory ids (0 = unknown). false when ship sid is not found. Call under seh_run.
    bool ship_inv_ids(int sid, int out[4])
    {
        out[0] = out[1] = out[2] = out[3] = 0;
        UObject* ship = flight_ship(sid);
        if (!ship || !alive(ship)) return false;
        int32_t v = 0;
        if (get_int_prop(ship, STR("InventoryID"), v)) out[0] = v;
        UObject* wd = get_obj_prop(ship, STR("WarpDrive"));
        if (wd && alive(wd) && get_int_prop(wd, STR("InventoryID"), v)) out[1] = v;
        out[2] = unit_inv_id();
        out[3] = player_inv_id();
        return true;
    }

    // text lines "slot\titem\tqty\n" for the non-empty slots of Inventory inv_id (slot 0-based). Returns row count, -1 when unreadable. Call under seh_run.
    int inv_slots_text(int inv_id, std::wstring& out)
    {
        std::string s; std::wstring err;
        if (!read_inventory(inv_id, s, err)) return -1;   // read_inventory lines: "S\titem\tamount\tmax\n", one per slot
        out.clear();
        int rows = 0, slot = -1;
        size_t p = 0;
        while (p < s.size())
        {
            size_t e = s.find('\n', p);
            if (e == std::string::npos) e = s.size();
            const std::string line = s.substr(p, e - p);
            p = e + 1;
            ++slot;
            const size_t t1 = line.find('\t');
            const size_t t2 = t1 == std::string::npos ? std::string::npos : line.find('\t', t1 + 1);
            const size_t t3 = t2 == std::string::npos ? std::string::npos : line.find('\t', t2 + 1);
            if (t3 == std::string::npos) continue;
            const std::string item = line.substr(t1 + 1, t2 - t1 - 1);
            const std::string qty = line.substr(t2 + 1, t3 - t2 - 1);
            if (item.empty() || qty == "0") continue;
            out += std::to_wstring(slot) + L"\t" + widen(item) + L"\t" + widen(qty) + L"\n";
            ++rows;
        }
        return rows;
    }
}
