// FILE: cpp/MSCore/msc_ghostdock_logic.hpp
// WHAT: pure decision of the ghostdock module: is a ship with DockID>0 a ghost (no live Dock object, no live Dock prop, not undocking). No game headers.
// USED BY: msc_ghostdock.hpp, tests/test_ghostdock_logic.cpp.
#pragma once
#include <cmath>
#include <set>
namespace
{
    enum GdVerdict { GD_NOT_READY = -3, GD_CLEAN = 0, GD_GHOST_DETACH = 1, GD_GHOST_ID_ONLY = 2 };
    struct GdStable { std::set<int> ids; unsigned long long since = 0; bool seen = false; };
    // true once the same id set has been observed for >= 10 s (since = first time this exact set was seen); a changed set restarts the clock. Empty set counts only when allow_empty.
    inline bool gd_stable_step(GdStable& st, const std::set<int>& ids, unsigned long long now_ms, bool allow_empty)
    {
        if (!st.seen || ids != st.ids) { st.ids = ids; st.since = now_ms; st.seen = true; return false; }
        if (ids.empty() && !allow_empty) return false;
        return now_ms - st.since >= 10000;
    }
    struct GdIn { int dock_id; bool docks_loaded; bool dock_found; bool dock_prop_alive; bool undocking; bool has_parent; };
    inline int gd_decide(const GdIn& i)
    {
        if (i.dock_id <= 0) return GD_CLEAN;
        if (!i.docks_loaded) return GD_NOT_READY;
        if (i.dock_found || i.dock_prop_alive || i.undocking) return GD_CLEAN;
        return i.has_parent ? GD_GHOST_DETACH : GD_GHOST_ID_ONLY;
    }
    // Undocked-ghost state (M2): DockID <= 0 but the actor still has an attach parent while the Dock is dead and the ship is not undocking.
    enum GdBVerdict { GDB_CLEAN = 0, GDB_DETACH = 1 };
    struct GdBIn { int dock_id; bool dock_prop_alive; bool undocking; bool has_parent; };
    inline int gd_decide_b(const GdBIn& i)
    {
        if (i.dock_id > 0) return GDB_CLEAN;   // docked state: gd_decide handles it
        return (i.dock_prop_alive || i.undocking || !i.has_parent) ? GDB_CLEAN : GDB_DETACH;
    }
    constexpr double GD_RESYNC_M = 50.0;   // actor further than this from the sim position after the detach is moved to it
    inline bool gd_resync_needed(bool resync_on, double dist_m) { return resync_on && dist_m > GD_RESYNC_M; }
    // sim position in actor frame (uu): (chunk * 2048 m + loc_raw / 65536) * 100. Same frame as rr_abs_m (rockreg) x 100.
    inline void gd_sim_uu(const long long ch[3], const double loc_raw[3], double out[3])
    {
        for (int i = 0; i < 3; ++i) out[i] = (static_cast<double>(ch[i]) * 2048.0 + loc_raw[i] / 65536.0) * 100.0;
    }
    inline double gd_dist_m(const double a_uu[3], const double b_uu[3])
    {
        const double dx = a_uu[0] - b_uu[0], dy = a_uu[1] - b_uu[1], dz = a_uu[2] - b_uu[2];
        return std::sqrt(dx * dx + dy * dy + dz * dz) / 100.0;
    }
}
