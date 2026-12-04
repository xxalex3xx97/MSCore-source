// FILE: tests/test_ghostdock_logic.cpp
// WHAT: native unit test for cpp/MSCore/msc_ghostdock_logic.hpp (ghost dock decision). Pure C++, no game headers.
#include <cstdio>
#include "msc_ghostdock_logic.hpp"

static int g_fail = 0;
static int g_run = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_run;                                                                 \
        if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static int dec(int id, bool loaded, bool found, bool prop, bool und, bool par) { return gd_decide(GdIn{ id, loaded, found, prop, und, par }); }

int main()
{
    CHECK(dec(0, true, false, false, false, true) == GD_CLEAN);
    CHECK(dec(-1, true, false, false, false, true) == GD_CLEAN);
    CHECK(dec(79791, false, false, false, false, true) == GD_NOT_READY);
    CHECK(dec(79791, true, true, false, false, true) == GD_CLEAN);
    CHECK(dec(79791, true, false, true, false, true) == GD_CLEAN);
    CHECK(dec(79791, true, false, false, true, true) == GD_CLEAN);
    CHECK(dec(79791, true, false, false, false, true) == GD_GHOST_DETACH);
    CHECK(dec(79791, true, false, false, false, false) == GD_GHOST_ID_ONLY);
    std::printf("test_ghostdock_logic: %d passed, %d failed\n", g_run - g_fail, g_fail);
    return g_fail ? 1 : 0;
}
