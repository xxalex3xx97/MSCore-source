// FILE: cpp/MSCore/msc_ghostdock_logic.hpp
// WHAT: pure decision of the ghostdock module: is a ship with DockID>0 a ghost (no live Dock object, no live Dock prop, not undocking). No game headers.
// USED BY: msc_ghostdock.hpp, tests/test_ghostdock_logic.cpp.
#pragma once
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
}
