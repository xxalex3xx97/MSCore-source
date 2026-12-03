// FILE: cpp/MSCore/msc_memwatch_logic.hpp
// WHAT: pure helpers of the memwatch module: GC trigger rule, growth ranking of call-site rows, pointer bucket index. std only, no game headers.
// USED BY: tests/test_memwatch_logic.cpp (msc_memwatch.hpp when added).
#pragma once
#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>

constexpr uint64_t MW_SOFT_BYTES   = 6ull<<30;
constexpr uint64_t MW_GROWTH_BYTES = 1500ull<<20;
constexpr uint64_t MW_MIN_GC_MS    = 120000;
constexpr uint64_t MW_LINE_MS      = 30000;
constexpr uint64_t MW_AFTER_MS     = 10000;

// GC due when private bytes over soft limit or grown past base by more than MW_GROWTH_BYTES; at most one GC per MW_MIN_GC_MS unless never_gc.
inline bool mw_gc_due(uint64_t priv, uint64_t base, uint64_t now_ms, uint64_t last_gc_ms, bool never_gc)
{
    if (!never_gc && now_ms - last_gc_ms < MW_MIN_GC_MS) return false;
    return priv > MW_SOFT_BYTES || priv > base + MW_GROWTH_BYTES;
}

struct MpRow { uint64_t key; uint64_t live; uint64_t prev; uint64_t cnt; uint64_t rva[8]; };

// top n rows by (live-prev) desc, only rows with live>prev; then prev:=live for ALL rows.
// Returns copies of the selected rows taken before the prev update (so prev is the old value).
// ponytail: full sort, O(N log N) per sample; fine for the 60 s sampler, upgrade to nth_element if N grows.
inline std::vector<MpRow> mp_top_growth(std::vector<MpRow>& rows, size_t n)
{
    std::vector<MpRow> grow;
    for (const MpRow& r : rows) if (r.live > r.prev) grow.push_back(r);
    std::sort(grow.begin(), grow.end(), [](const MpRow& a, const MpRow& b)
    {
        const uint64_t da = a.live - a.prev, db = b.live - b.prev;
        return da > db || (da == db && a.key < b.key);
    });
    if (grow.size() > n) grow.resize(n);
    for (MpRow& r : rows) r.prev = r.live;
    return grow;
}

inline uint32_t mp_idx(uint64_t ptr){ return (uint32_t)(((ptr>>4) * 0x9E3779B97F4A7C15ull) >> 40); }
