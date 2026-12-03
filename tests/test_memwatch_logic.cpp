// FILE: tests/test_memwatch_logic.cpp
// WHAT: native unit test for cpp/MSCore/msc_memwatch_logic.hpp (GC trigger rule, growth ranking, pointer bucket range). Pure C++, no game headers.
#include <cstdio>
#include "msc_memwatch_logic.hpp"

static int g_fail = 0;
static int g_run = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_run;                                                                 \
        if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

static const uint64_t MB = 1ull << 20;

static MpRow row(uint64_t key, uint64_t live, uint64_t prev)
{
    MpRow r{};
    r.key = key; r.live = live; r.prev = prev;
    return r;
}

int main()
{
    // gc trigger
    CHECK(!mw_gc_due(5000 * MB, 5000 * MB, 1000000, 0, false));          // under 6 GB, no growth
    CHECK(mw_gc_due(6200 * MB, 6200 * MB, 1000000, 0, true));           // over 6 GB, never GCed before
    CHECK(mw_gc_due(5600 * MB, 4000 * MB, 1000000, 0, false));           // grew 1600 MB past base
    CHECK(!mw_gc_due(7000 * MB, 6000 * MB, 100000, 40000, false));       // only 60 s since last GC

    // growth ranking
    std::vector<MpRow> rows = { row(1, 100, 50), row(2, 40, 60), row(3, 500, 100), row(4, 300, 200), row(5, 10, 0) };
    std::vector<MpRow> top = mp_top_growth(rows, 2);
    CHECK(top.size() == 2);
    if (top.size() == 2)
    {
        CHECK(top[0].key == 3 && top[1].key == 4);                       // growth 400, then 100 (row 1 at 50 cut by n=2)
        CHECK(top[0].prev == 100 && top[1].prev == 200);                 // copies keep pre-update prev
    }
    CHECK(rows[1].prev == 40);                                           // shrunk row still updated
    bool all_synced = true;
    for (const MpRow& r : rows) if (r.prev != r.live) all_synced = false;
    CHECK(all_synced);

    // n large: all growing rows returned, shrunk row 2 skipped
    std::vector<MpRow> rows2 = { row(1, 100, 50), row(2, 40, 60), row(3, 500, 100), row(4, 300, 200), row(5, 10, 0) };
    std::vector<MpRow> all4 = mp_top_growth(rows2, 10);
    CHECK(all4.size() == 4);                                             // row 2 skipped
    for (const MpRow& r : all4) CHECK(r.key != 2);

    // pointer bucket index stays in 24 bits
    CHECK(mp_idx(0) < (1u << 24));
    CHECK(mp_idx(0xFFFFFFFFFFFFFFFFull) < (1u << 24));
    CHECK(mp_idx(0x7FF612345670ull) < (1u << 24));

    std::printf("test_memwatch_logic: %d passed, %d failed\n", g_run - g_fail, g_fail);
    return g_fail == 0 ? 0 : 1;
}
