// FILE: cpp/MSCore/msc_nullcls_stub.hpp
// WHAT: pure code of the null-class guard (see msc_nullcls.hpp): site parser + stub builder + 8-byte patch bytes. No game or Windows API, so
//       tests\test_nullcls_stub.cpp runs it against fake functions in executable memory.
// GAME BUG: the game inlines `UClass::GetDefaultObject` after a Cast of a TSubclassOf (design blueprints: Blocks / Machines arrays). When the class
//       failed to load (a design with a class path that does not exist) the Cast result is null and the code reads [null+0x110] -> access violation.
//       Every such site looks like (rbx stands for any register except rsp/r12):
//           xor ebx,ebx                         ; the null join of the cast
//           cmp qword ptr [rbx+0x110],0         ; <- SITE (8 bytes: REX 83 /7 disp32 imm8)
//           jne ok
//           mov rcx,rbx ; call GetDefaultObject
//         ok: mov rax,[rbx+0x110] ; test rax,rax ; je SKIP     ; the game already skips a class that has no default object
// STUB (per site, 64 bytes): `test reg,reg / je null / <the 8 original cmp bytes> / jmp [rip+0] -> site+8`, null: `lock inc [counter] / xor eax,eax /
//       jmp [rip+0] -> SKIP`. A null class is therefore handled exactly like a class without default object (rax=0, ZF=1 as after `test rax,rax`).
//       Counter (uint32) at +56. Uses no stack and no register other than rax before the skip.
// PATCH: `E9 rel32` + the ORIGINAL bytes 5..7, written in ONE interlocked 8-byte compare-exchange (same scheme as msc_designer_stub.hpp);
//       the jne at site+8 is never touched.
// DEPENDS ON: standard library only. USED BY: msc_nullcls.hpp, tests\test_nullcls_stub.cpp.
#pragma once

#include <cstdint>
#include <cstring>

namespace
{
    constexpr size_t NC_SITE_LEN = 8;       // the cmp instruction that is replaced
    constexpr size_t NC_STUB_SIZE = 64;
    constexpr size_t NC_COUNTER_OFF = 56;

    struct NcSite
    {
        uint64_t va = 0;        // address of the cmp
        uint64_t call = 0;      // GetDefaultObject helper the site calls (identical for all sites of one build)
        uint64_t skip = 0;      // where the game goes when the class has no default object
        uint8_t reg = 0;        // register code 0..7 (never 4)
        bool ext = false;       // REX.B (r8..r15)
        uint8_t orig[NC_SITE_LEN] = {};
    };

    // WHAT: true when txt[off..] is a full site (shape above). txt = start of the scanned bytes (n long), va = address of txt[off]. Reads only
    //       txt[off-3 .. off+34), checked against n.
    [[maybe_unused]] bool nc_parse_site(const uint8_t* txt, size_t n, size_t off, uint64_t va, NcSite& s)
    {
        if (off < 3 || off + 34 > n) return false;
        const uint8_t* b = txt + off;
        const uint8_t rex = b[0];
        if (rex != 0x48 && rex != 0x49) return false;
        if (b[1] != 0x83 || (b[2] & 0xF8) != 0xB8) return false;
        if (b[3] != 0x10 || b[4] != 0x01 || b[5] != 0 || b[6] != 0 || b[7] != 0) return false;        // disp32 0x110, imm8 0
        const uint8_t reg = b[2] & 7;
        if (reg == 4) return false;                                                                     // rsp/r12 need a SIB byte
        if (b[8] != 0x75 || b[9] != 0x08) return false;                                                // jne rel8 -> the `mov rax,[reg+0x110]` at +18
        if (b[10] != rex || b[11] != 0x8B || b[12] != (0xC8 | reg)) return false;                      // mov rcx,reg
        if (b[13] != 0xE8) return false;                                                                // call rel32
        if (b[18] != rex || b[19] != 0x8B || b[20] != (0x80 | reg)) return false;                      // mov rax,[reg+0x110]
        if (b[21] != 0x10 || b[22] != 0x01 || b[23] != 0 || b[24] != 0) return false;
        if (b[25] != 0x48 || b[26] != 0x85 || b[27] != 0xC0) return false;                             // test rax,rax
        const uint8_t xr = static_cast<uint8_t>(0xC0 | (reg << 3) | reg);                              // xor r32,r32 of the same register just before
        if (!(b[-2] == 0x31 || b[-2] == 0x33) || b[-1] != xr) return false;
        if (rex == 0x49 && b[-3] != 0x45) return false;
        if (rex == 0x48 && b[-3] == 0x45) return false;
        int32_t rc;
        memcpy(&rc, b + 14, 4);
        s.call = va + 18 + static_cast<int64_t>(rc);
        if (b[28] == 0x74) s.skip = va + 30 + static_cast<int64_t>(static_cast<int8_t>(b[29]));
        else if (b[28] == 0x0F && b[29] == 0x84)
        {
            int32_t rj;
            memcpy(&rj, b + 30, 4);
            s.skip = va + 34 + static_cast<int64_t>(rj);
        }
        else return false;
        s.va = va;
        s.reg = reg;
        s.ext = rex == 0x49;
        memcpy(s.orig, b, NC_SITE_LEN);
        return true;
    }

    // WHAT: writes the stub for one site into mem (>= NC_STUB_SIZE bytes); counter zeroed.
    [[maybe_unused]] void nc_build_stub(uint8_t* mem, const NcSite& s)
    {
        memset(mem, 0xCC, NC_STUB_SIZE);
        mem[0] = s.ext ? 0x4D : 0x48;                                   // test reg,reg
        mem[1] = 0x85;
        mem[2] = static_cast<uint8_t>(0xC0 | (s.reg << 3) | s.reg);
        mem[3] = 0x74;                                                  // je null (+27)
        mem[4] = 0x16;
        memcpy(mem + 5, s.orig, NC_SITE_LEN);                           // the original cmp
        const uint8_t jmp[6] = { 0xFF, 0x25, 0, 0, 0, 0 };              // jmp [rip+0] -> the qword that follows
        memcpy(mem + 13, jmp, sizeof jmp);
        const uint64_t back = s.va + NC_SITE_LEN;
        memcpy(mem + 19, &back, 8);
        mem[27] = 0xF0; mem[28] = 0xFF; mem[29] = 0x05;                 // lock inc dword ptr [rip+disp]
        const int32_t disp = static_cast<int32_t>(NC_COUNTER_OFF) - 34; // rip after the lock inc = +34
        memcpy(mem + 30, &disp, 4);
        mem[34] = 0x31; mem[35] = 0xC0;                                 // xor eax,eax
        memcpy(mem + 36, jmp, sizeof jmp);
        memcpy(mem + 42, &s.skip, 8);
        memset(mem + NC_COUNTER_OFF, 0, 4);
    }

    // WHAT: the 8 bytes written over the site: `E9 rel32` + orig[5..7].
    [[maybe_unused]] void nc_patch_bytes(const uint8_t* orig, int32_t rel, uint8_t out[NC_SITE_LEN])
    {
        memcpy(out, orig, NC_SITE_LEN);
        out[0] = 0xE9;
        memcpy(out + 1, &rel, 4);
    }
}
