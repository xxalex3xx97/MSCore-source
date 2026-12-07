// FILE: tests/test_ghostdock_logic.cpp
// WHAT: native unit test for cpp/MSCore/msc_ghostdock_logic.hpp (ghost dock decision). Pure C++, no game headers.
#include <cmath>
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

    // gd_stable_step: id set must stay the same for >= 10 s before heal may act
    {
        GdStable st; const std::set<int> a{ 1, 2 }, b{ 3 }, e{};
        CHECK(gd_stable_step(st, a, 0, false) == false);          // (a) first sample
        CHECK(gd_stable_step(st, a, 10000, false) == true);       // (b) same set after 10000 ms
        GdStable s2;
        CHECK(gd_stable_step(s2, a, 0, false) == false);
        CHECK(gd_stable_step(s2, a, 9999, false) == false);       // (c) same set after 9999 ms
        GdStable s3;
        CHECK(gd_stable_step(s3, a, 0, false) == false);
        CHECK(gd_stable_step(s3, b, 10000, false) == false);      // (d) changed set resets clock
        CHECK(gd_stable_step(s3, b, 20000, false) == true);       // 10 s after the change
        GdStable s4;
        CHECK(gd_stable_step(s4, e, 0, false) == false);          // (e) empty, allow_empty=false
        CHECK(gd_stable_step(s4, e, 10000, false) == false);
        CHECK(gd_stable_step(s4, e, 20000, false) == false);
        GdStable s5;
        CHECK(gd_stable_step(s5, e, 0, true) == false);           // (e) empty, allow_empty=true
        CHECK(gd_stable_step(s5, e, 10000, true) == true);
    }
    CHECK(gd_decide_b(GdBIn{ 0, false, false, true }) == GDB_DETACH);
    CHECK(gd_decide_b(GdBIn{ -1, false, false, true }) == GDB_DETACH);
    CHECK(gd_decide_b(GdBIn{ 0, false, false, false }) == GDB_CLEAN);
    CHECK(gd_decide_b(GdBIn{ 0, true, false, true }) == GDB_CLEAN);
    CHECK(gd_decide_b(GdBIn{ 0, false, true, true }) == GDB_CLEAN);
    CHECK(gd_decide_b(GdBIn{ 79791, false, false, true }) == GDB_CLEAN);
    CHECK(gd_resync_needed(true, 50.1) && !gd_resync_needed(true, 50.0) && !gd_resync_needed(true, 0.0));
    CHECK(!gd_resync_needed(false, 763.0));
    {
        const long long ch0[3] = { 0, 0, 0 }, ch1[3] = { 1, -1, 0 };
        const double l0[3] = { 65536.0 * 10, 0, 0 }, l1[3] = { 0, 65536.0 * 2, 65536.0 };
        double o[3];
        gd_sim_uu(ch0, l0, o);
        CHECK(std::fabs(o[0] - 1000.0) < 1e-6 && o[1] == 0.0 && o[2] == 0.0);
        gd_sim_uu(ch1, l1, o);
        CHECK(std::fabs(o[0] - 204800.0) < 1e-6 && std::fabs(o[1] - (-204800.0 + 200.0)) < 1e-6 && std::fabs(o[2] - 100.0) < 1e-6);
        const double a[3] = { 0, 0, 0 }, b[3] = { 300, 400, 0 };
        CHECK(std::fabs(gd_dist_m(a, b) - 5.0) < 1e-9);
    }
    std::printf("test_ghostdock_logic: %d passed, %d failed\n", g_run - g_fail, g_fail);
    return g_fail ? 1 : 0;
}
