// FILE: tests/test_nullcls_stub.cpp
// WHAT: runs the null-class guard (cpp/MSCore/msc_nullcls_stub.hpp) against fake functions in executable memory that have exactly the game's shape
//       (xor reg / cmp [reg+0x110],0 / jne / mov rcx,reg / call / mov rax,[reg+0x110] / test / je SKIP) for rbx, rdi, r13 and r14.
//       Checks: the parser finds the site and the skip target, rejects broken shapes; patched, a NULL class goes to SKIP and is counted, a class with a
//       default object and a class without one behave as before and are not counted; the 8-byte patch/restore round-trips.
//       Windows x64 only (SKIP elsewhere).
// RUN: scripts\test-native.ps1. Exit 1 on any failed CHECK.
#include <cstdio>
#include <vector>
#include "msc_designer_stub.hpp"
#include "msc_nullcls_stub.hpp"
#if defined(_WIN64)
#include <Windows.h>

static int g_fail = 0;
#define CHECK(cond) do { if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

// builds the fake for register reg (0..7, never 4) / ext; returns the offset of the site (the cmp) inside the function at fn
static size_t build_fake(uint8_t* fn, uint8_t reg, bool ext, uint8_t* helper, bool longJe)
{
    std::vector<uint8_t> c;
    auto put = [&](std::initializer_list<uint8_t> b) { for (uint8_t v : b) c.push_back(v); };
    const uint8_t rex = ext ? 0x49 : 0x48;
    if (ext) put({ 0x41, static_cast<uint8_t>(0x50 | reg) }); else put({ static_cast<uint8_t>(0x50 | reg) });          // push reg
    put({ rex, 0x89, static_cast<uint8_t>(0xC8 | reg) });                                                           // mov reg,rcx
    put({ ext ? uint8_t(0x4D) : uint8_t(0x48), 0x85, static_cast<uint8_t>(0xC0 | (reg << 3) | reg) });             // test reg,reg
    put({ 0x75, static_cast<uint8_t>(ext ? 3 : 2) });                                                               // jne Lcmp (over the xor)
    if (ext) put({ 0x45 });
    put({ 0x33, static_cast<uint8_t>(0xC0 | (reg << 3) | reg) });                                                   // xor r32,r32 (null join)
    const size_t site = c.size();
    put({ rex, 0x83, static_cast<uint8_t>(0xB8 | reg), 0x10, 0x01, 0, 0, 0 });                                      // cmp qword ptr [reg+0x110],0
    put({ 0x75, 0x08 });                                                                                            // jne -> mov rax
    put({ rex, 0x8B, static_cast<uint8_t>(0xC8 | reg) });                                                           // mov rcx,reg
    put({ 0xE8, 0, 0, 0, 0 });                                                                                      // call helper (fixed below)
    const size_t callEnd = c.size();
    put({ rex, 0x8B, static_cast<uint8_t>(0x80 | reg), 0x10, 0x01, 0, 0 });                                         // mov rax,[reg+0x110]
    put({ 0x48, 0x85, 0xC0 });                                                                                      // test rax,rax
    const size_t popLen = ext ? 2 : 1;
    if (longJe) { put({ 0x0F, 0x84 }); const int32_t r = static_cast<int32_t>(5 + popLen + 1); for (int i = 0; i < 4; ++i) put({ static_cast<uint8_t>((r >> (8 * i)) & 0xFF) }); }   // je SKIP (rel32)
    else put({ 0x74, static_cast<uint8_t>(5 + popLen + 1) });                                                       // je SKIP
    put({ 0xB8, 2, 0, 0, 0 });                                                                                      // mov eax,2   (class with a default object)
    if (ext) put({ 0x41, static_cast<uint8_t>(0x58 | reg) }); else put({ static_cast<uint8_t>(0x58 | reg) });       // pop reg
    put({ 0xC3 });
    put({ 0xB8, 3, 0, 0, 0 });                                                                                      // SKIP: mov eax,3
    if (ext) put({ 0x41, static_cast<uint8_t>(0x58 | reg) }); else put({ static_cast<uint8_t>(0x58 | reg) });
    put({ 0xC3 });
    const int32_t rel = static_cast<int32_t>(helper - (fn + callEnd));
    memcpy(&c[callEnd - 4], &rel, 4);
    memcpy(fn, c.data(), c.size());
    return site;
}

int main()
{
    uint8_t* mem = static_cast<uint8_t*>(VirtualAlloc(nullptr, 65536, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE));
    CHECK(mem != nullptr);
    if (!mem) return 1;
    uint8_t* helper = mem + 60000;
    helper[0] = 0xC3;   // the "GetDefaultObject" call: returns at once, changes nothing
    struct V { uint8_t reg; bool ext; bool longJe; const char* name; } vars[] = { { 3, false, false, "rbx" }, { 7, false, false, "rdi" }, { 5, true, false, "r13" }, { 6, true, false, "r14" }, { 3, false, true, "rbx long je" }, { 6, true, true, "r14 long je" } };
    using Fn = int (*)(void*);
    uint8_t cdoObj[0x200] = {}, noCdoObj[0x200] = {};
    uint64_t dummyCdo = 1;
    memcpy(cdoObj + 0x110, &dummyCdo, 8);
    int k = 0;
    for (const V& v : vars)
    {
        uint8_t* fn = mem + 4096 * (1 + k);                 // fake function
        uint8_t* stubMem = mem + 4096 * (1 + k) + 2048;     // its stub
        const size_t site = build_fake(fn, v.reg, v.ext, helper, v.longJe);
        const Fn f = reinterpret_cast<Fn>(fn);
        // original behaviour (no null case is run unpatched: it would fault like the game)
        CHECK(f(cdoObj) == 2);
        CHECK(f(noCdoObj) == 3);

        NcSite s;
        CHECK(nc_parse_site(fn, 4096, site, reinterpret_cast<uint64_t>(fn + site), s));
        CHECK(s.reg == v.reg && s.ext == v.ext && s.call == reinterpret_cast<uint64_t>(helper));
        CHECK(s.skip == reinterpret_cast<uint64_t>(fn + site + 30 + 5 + (v.ext ? 2 : 1) + 1 + (v.longJe ? 4 : 0)));   // the je target: the SKIP block
        // broken shapes are rejected
        { uint8_t save = fn[site - 1]; fn[site - 1] = 0x90; NcSite t; CHECK(!nc_parse_site(fn, 4096, site, reinterpret_cast<uint64_t>(fn + site), t)); fn[site - 1] = save; }
        { uint8_t save = fn[site + 8]; fn[site + 8] = 0xEB; NcSite t; CHECK(!nc_parse_site(fn, 4096, site, reinterpret_cast<uint64_t>(fn + site), t)); fn[site + 8] = save; }
        { uint8_t save = fn[site + 27]; fn[site + 27] = 0xC1; NcSite t; CHECK(!nc_parse_site(fn, 4096, site, reinterpret_cast<uint64_t>(fn + site), t)); fn[site + 27] = save; }

        nc_build_stub(stubMem, s);
        volatile uint32_t* counter = reinterpret_cast<volatile uint32_t*>(stubMem + NC_COUNTER_OFF);
        const int32_t rel = static_cast<int32_t>(stubMem - (fn + site + 5));
        uint8_t jmp8[NC_SITE_LEN];
        nc_patch_bytes(s.orig, rel, jmp8);
        CHECK(dg_cas8(fn + site, s.orig, jmp8));
        CHECK(!dg_cas8(fn + site, s.orig, jmp8));           // already patched
        CHECK(memcmp(fn + site + 5, s.orig + 5, 3) == 0);    // bytes 5..7 unchanged
        CHECK(f(cdoObj) == 2 && *counter == 0);              // class with a default object: untouched
        CHECK(f(noCdoObj) == 3 && *counter == 0);            // class without one: untouched, not counted
        CHECK(f(nullptr) == 3 && *counter == 1);             // NULL class: skipped like "no default object", counted
        CHECK(f(nullptr) == 3 && *counter == 2);
        CHECK(dg_cas8(fn + site, jmp8, s.orig));             // restore
        CHECK(memcmp(fn + site, s.orig, NC_SITE_LEN) == 0);
        CHECK(f(cdoObj) == 2);
        ++k;
    }
    if (g_fail == 0) std::printf("PASS test_nullcls_stub\n");
    return g_fail ? 1 : 0;
}
#else
int main() { std::printf("SKIP test_nullcls_stub (Windows x64 only)\n"); return 0; }
#endif
