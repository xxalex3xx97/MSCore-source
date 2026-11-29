// FILE: cpp/MSCore/msc_nullcls.hpp
// WHAT: null-class guard for the design blueprint code. WORKAROUND for a game bug: when a saved design (Designs\*.sav) names a class that does not exist
//       (the file loads a NULL class into BuildBlueprint.Blocks / Connectors / Machines), the game casts it, gets null and reads [null+0x110]
//       (UClass::ClassDefaultObject, inlined GetDefaultObject) with no check: EXCEPTION_ACCESS_VIOLATION reading 0x110 as soon as the design is
//       hovered in the build menu. Seen with a site-exported design whose Relic Synthesizer machines used a made-up class path.
// HOW: the inlined sequence appears at many places; the ones that already handle "class has no default object" by skipping the entry have an exact
//      shape (msc_nullcls_stub.hpp, nc_parse_site: xor reg / cmp [reg+0x110],0 / jne / mov rcx,reg / call / mov rax,[reg+0x110] / test / je SKIP).
//      All such sites are found by scanning .text (no fixed address, so a game update that moves code still matches). For every site the 8 byte
//      `cmp` is replaced by `jmp stub` in ONE interlocked 8-byte compare-exchange; the stub treats a null class like a class without default
//      object (jumps to the game's own SKIP target) and counts the hit. Non-null classes run the original cmp unchanged.
// FAIL CLOSED: no site, sites that call different helpers (only the most common helper's sites are patched), no memory near the module, a site whose
//      live bytes changed, VirtualProtect/write fault => that site (or all) stays untouched, caps row nullcls_guard=off:<why>, log
//      "COMPAT nullcls_guard ...". Kill switch: file Mods\MSCore\nullcls_guard_off.txt (checked at start) or MSCoreNative_nullcls_guard(false)
//      (restores every site with one interlocked store each; the stub page stays allocated because a thread may still be inside it).
// LIMIT: only sites with the skip shape are covered. Other readers of a null class in the same code (no skip path) still crash; the hits log tells
//      which site fired, a crash outside the list means a new site.
// LOG: "COMPAT nullcls_guard on sites=<n> call=0x<rva>" at install; Lua (mscore_nullcls.lua) logs "NULLCLS GUARD ..." with the per-site counts.
// DEPENDS ON: msc_designer.hpp (DgFreeze, dg_cas8 via msc_designer_stub.hpp), msc_refund.hpp (ref_alloc_near, ref_seh_copy), msc_natives.hpp
//      (nat_ranges), msc_caps.hpp, msc_nullcls_stub.hpp.
// USED BY: dllmain.cpp (MSCoreNative_nullcls_guard / _status, on_lua_start install, destructor restore).
#pragma once

#include "msc_designer.hpp"
#include "msc_nullcls_stub.hpp"

namespace
{
    constexpr size_t NC_MAX_SITES = 60;   // one 4096 byte stub page

    struct NcState
    {
        bool tried = false, patched = false, restoreLogged = false;
        uint8_t* mem = nullptr;
        std::vector<NcSite> sites;                 // patched sites (va = absolute)
        std::vector<uint8_t*> target;              // same order
        std::vector<std::array<uint8_t, NC_SITE_LEN>> jmp8;
        uint64_t base = 0;
        std::string status = "off";
    };
    NcState g_nc;

    // candidate positions of `REX 83 /7 disp32=0x110 imm8=0` in [p, p+n). Plain function (no destructors) so it can use SEH.
    size_t nc_seh_scan(const uint8_t* p, size_t n, size_t* out, size_t cap, bool& ok)
    {
        size_t k = 0;
        ok = true;
        __try
        {
            for (size_t i = 3; i + 32 < n; ++i)
            {
                if (p[i + 1] != 0x83 || p[i + 3] != 0x10 || p[i + 4] != 0x01) continue;
                if (p[i] != 0x48 && p[i] != 0x49) continue;
                if ((p[i + 2] & 0xF8) != 0xB8 || p[i + 5] != 0 || p[i + 6] != 0 || p[i + 7] != 0) continue;
                if (k < cap) out[k] = i;
                ++k;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER) { ok = false; }
        return k;
    }

    bool nc_seh_cas8(uint8_t* p, const uint8_t* expect, const uint8_t* want)
    {
        __try { return dg_cas8(p, expect, want); }
        __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    }

    // atomic 8-byte swap at t (expect -> want), page made RWX around the write; threads parked when the 8 bytes straddle a cache line
    bool nc_swap(uint8_t* t, const uint8_t* expect, const uint8_t* want)
    {
        DWORD old = 0;
        if (!VirtualProtect(t, NC_SITE_LEN, PAGE_EXECUTE_READWRITE, &old)) return false;
        bool ok = false;
        if ((reinterpret_cast<uintptr_t>(t) & 63) > 56)
        {
            DgFreeze fz;
            if (fz.ok) ok = nc_seh_cas8(t, expect, want);
        }
        else ok = nc_seh_cas8(t, expect, want);
        DWORD tmp = 0;
        VirtualProtect(t, NC_SITE_LEN, old, &tmp);
        FlushInstructionCache(GetCurrentProcess(), t, NC_SITE_LEN);
        return ok;
    }

    // total hits and "rva:n,rva:n" of the sites with hits
    uint32_t nc_hits(std::string* detail = nullptr)
    {
        uint32_t total = 0;
        if (!g_nc.mem) return 0;
        for (size_t i = 0; i < g_nc.sites.size(); ++i)
        {
            uint32_t v = 0;
            ref_seh_copy(g_nc.mem + i * NC_STUB_SIZE + NC_COUNTER_OFF, reinterpret_cast<uint8_t*>(&v), 4);
            total += v;
            if (v && detail)
            {
                char b[40];
                snprintf(b, sizeof b, "%s0x%llx:%u", detail->empty() ? "" : ",", static_cast<unsigned long long>(g_nc.sites[i].va - g_nc.base), v);
                *detail += b;
            }
        }
        return total;
    }

    std::string nc_status_line()
    {
        std::string d;
        const uint32_t n = nc_hits(&d);
        return g_nc.status + " blocked=" + std::to_string(n) + (d.empty() ? "" : " by=" + d);
    }

    bool nc_fail(const std::string& why)
    {
        g_nc.status = "COMPAT nullcls_guard failed: " + why;
        caps_add("nullcls_guard", false, why);
        msc_log(widen(g_nc.status));
        return false;
    }

    // WHAT: scan, verify and patch every site. true = at least one site patched. A failed verification is final for the process; after a
    //       successful nc_uninstall the whole run happens again.
    bool nc_install()
    {
        if (g_nc.tried) return g_nc.patched;
        g_nc.tried = true;
        const uint8_t* base = reinterpret_cast<const uint8_t*>(GetModuleHandleW(nullptr));
        if (!base) return nc_fail("no module base");
        g_nc.base = reinterpret_cast<uint64_t>(base);
        const std::vector<NatRange> ranges = nat_ranges(base);
        if (ranges.size() != 1) return nc_fail(".text section not found");
        const uint8_t* txt = ranges[0].p;
        const size_t n = ranges[0].n;
        std::vector<size_t> cand(4096);
        bool ok = true;
        const size_t nc = nc_seh_scan(txt, n, cand.data(), cand.size(), ok);
        if (!ok) return nc_fail("scan faulted");
        if (nc > cand.size()) return nc_fail("too many candidates (" + std::to_string(nc) + ")");
        std::vector<NcSite> found;
        for (size_t i = 0; i < nc; ++i)
        {
            NcSite s;
            bool parsed = false;
            uint8_t buf[48];
            // re-read through the SEH copy: the scan already proved the bytes readable, this keeps nc_parse_site free of faults
            if (cand[i] >= 3 && ref_seh_copy(txt + cand[i] - 3, buf, sizeof buf))
                parsed = nc_parse_site(buf, sizeof buf, 3, reinterpret_cast<uint64_t>(txt + cand[i]), s);
            if (parsed) found.push_back(s);
        }
        if (found.empty()) return nc_fail("no site matched the pattern");
        // all sites of one build call the same GetDefaultObject helper: keep the group of the most common one
        uint64_t best = 0;
        size_t bestn = 0;
        for (const NcSite& a : found)
        {
            size_t c = 0;
            for (const NcSite& b : found) c += b.call == a.call;
            if (c > bestn) { bestn = c; best = a.call; }
        }
        std::vector<NcSite> sites;
        for (const NcSite& a : found)
            if (a.call == best) sites.push_back(a);
        if (sites.size() > NC_MAX_SITES) return nc_fail("too many sites (" + std::to_string(sites.size()) + ")");
        const bool fresh = g_nc.mem == nullptr;
        if (fresh)
        {
            g_nc.mem = ref_alloc_near(reinterpret_cast<uint8_t*>(sites[0].va));
            if (!g_nc.mem) return nc_fail("no executable memory near the module");
        }
        else
        {
            // the old stub page is reused as is: it only fits the same sites (addresses and skip targets) in the same order
            bool same = g_nc.sites.size() == sites.size();
            for (size_t i = 0; same && i < sites.size(); ++i) same = g_nc.sites[i].va == sites[i].va && g_nc.sites[i].skip == sites[i].skip && g_nc.sites[i].reg == sites[i].reg && g_nc.sites[i].ext == sites[i].ext;
            if (!same) return nc_fail("site list changed since the last install");
        }
        std::vector<uint8_t*> target;
        std::vector<std::array<uint8_t, NC_SITE_LEN>> jmp8;
        for (size_t i = 0; i < sites.size(); ++i)
        {
            uint8_t* const t = reinterpret_cast<uint8_t*>(sites[i].va);
            uint8_t* const stub = g_nc.mem + i * NC_STUB_SIZE;
            const int64_t rel = reinterpret_cast<int64_t>(stub) - reinterpret_cast<int64_t>(t + 5);
            if (rel <= -0x7fff0000LL || rel >= 0x7fff0000LL)
            {
                if (fresh) { VirtualFree(g_nc.mem, 0, MEM_RELEASE); g_nc.mem = nullptr; }
                return nc_fail("stub out of rel32 range");
            }
            std::array<uint8_t, NC_SITE_LEN> j{};
            nc_patch_bytes(sites[i].orig, static_cast<int32_t>(rel), j.data());
            target.push_back(t);
            jmp8.push_back(j);
        }
        g_nc.sites = sites;
        g_nc.target = target;
        g_nc.jmp8 = jmp8;
        if (fresh)
        {
            for (size_t i = 0; i < sites.size(); ++i) nc_build_stub(g_nc.mem + i * NC_STUB_SIZE, sites[i]);
            FlushInstructionCache(GetCurrentProcess(), g_nc.mem, NC_STUB_SIZE * sites.size());
        }
        size_t done = 0;
        for (size_t i = 0; i < sites.size(); ++i)
            if (nc_swap(target[i], sites[i].orig, jmp8[i].data())) ++done;
            else msc_log(widen("COMPAT nullcls_guard site 0x" + std::to_string(sites[i].va - g_nc.base) + " not patched (bytes changed or write faulted)"));
        if (done == 0)
        {
            if (fresh) { VirtualFree(g_nc.mem, 0, MEM_RELEASE); g_nc.mem = nullptr; g_nc.sites.clear(); g_nc.target.clear(); g_nc.jmp8.clear(); }
            return nc_fail("no site could be patched");
        }
        g_nc.patched = true;
        char s[96];
        snprintf(s, sizeof s, "on sites=%zu/%zu call=0x%llx", done, sites.size(), static_cast<unsigned long long>(best - g_nc.base));
        g_nc.status = s;
        caps_add("nullcls_guard", true, "");
        msc_log(widen(std::string("COMPAT nullcls_guard ") + s));
        return true;
    }

    // WHAT: original bytes back at every patched site. Silent, never throws. true = every site is original again (or never patched).
    bool nc_restore_bytes() noexcept
    {
        if (!g_nc.patched) return true;
        bool all = true;
        try
        {
            for (size_t i = 0; i < g_nc.target.size(); ++i)
            {
                // a site that is not in the patched state (never patched, or already restored) fails the compare and is fine
                uint8_t cur[NC_SITE_LEN];
                if (!ref_seh_copy(g_nc.target[i], cur, NC_SITE_LEN)) { all = false; continue; }
                if (memcmp(cur, g_nc.sites[i].orig, NC_SITE_LEN) == 0) continue;
                if (!nc_swap(g_nc.target[i], g_nc.jmp8[i].data(), g_nc.sites[i].orig)) all = false;
            }
        }
        catch (...) { return false; }
        if (all) g_nc.patched = false;
        return all;
    }

    // WHAT: kill switch. Success: status "off: <why>", module disabled, install may run again. Failure: guard stays "on".
    bool nc_uninstall(const char* why)
    {
        if (!g_nc.patched) return true;
        if (nc_restore_bytes())
        {
            g_nc.tried = false;
            g_nc.status = std::string("off: ") + why;
            module_disable(L"nullcls_guard", widen(why));
            return true;
        }
        g_nc.status = std::string("restore failed: could not write the original bytes back at every site, guard still ON (") + why + ")";
        if (!g_nc.restoreLogged) { g_nc.restoreLogged = true; msc_log(widen("COMPAT nullcls_guard " + g_nc.status)); }
        return false;
    }
}
