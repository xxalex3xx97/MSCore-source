// FILE: cpp/MSCore/msc_ghostdock_logic.hpp
// WHAT: pure decision of the ghostdock module: is a ship with DockID>0 a ghost (no live Dock object, no live Dock prop, not undocking). No game headers.
// USED BY: msc_ghostdock.hpp, tests/test_ghostdock_logic.cpp.
#pragma once
namespace
{
    enum GdVerdict { GD_NOT_READY = -3, GD_CLEAN = 0, GD_GHOST_DETACH = 1, GD_GHOST_ID_ONLY = 2 };
    struct GdIn { int dock_id; bool docks_loaded; bool dock_found; bool dock_prop_alive; bool undocking; bool has_parent; };
    inline int gd_decide(const GdIn& i)
    {
        if (i.dock_id <= 0) return GD_CLEAN;
        if (!i.docks_loaded) return GD_NOT_READY;
        if (i.dock_found || i.dock_prop_alive || i.undocking) return GD_CLEAN;
        return i.has_parent ? GD_GHOST_DETACH : GD_GHOST_ID_ONLY;
    }
}
