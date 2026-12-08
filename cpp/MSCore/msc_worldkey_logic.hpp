// FILE: cpp/MSCore/msc_worldkey_logic.hpp
// WHAT: pure world-key rules (no game headers): clean slot name -> key, state machine of the key/gen/ready triple, file line text.
// WHY: the key names one save for per-save settings. Autosave shares its base save. Test: tests/test_worldkey_logic.cpp.
// KEY: slot minus trailing _S/_M, minus "-Autosave" (case-insensitive), minus _S/_M again, lowercased, each char outside [a-z0-9 _.-] -> %XX (uppercase hex of the byte, so UTF-8 names are stable).
// USED BY: msc_worldkey.hpp.
#pragma once
#include <string>

inline bool wk_ends_ci(const std::string& s, const char* suf)
{
    size_t n = 0; while (suf[n]) ++n;
    if (s.size() < n) return false;
    for (size_t i = 0; i < n; ++i)
    {
        char a = s[s.size() - n + i], b = suf[i];
        if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + 32);
        if (a != b) return false;
    }
    return true;
}
inline void wk_strip_sm(std::string& s)
{
    if (s.size() >= 2 && s[s.size() - 2] == '_' && (s.back() == 'S' || s.back() == 'M' || s.back() == 's' || s.back() == 'm')) s.resize(s.size() - 2);
}
// "-Autosave" with an optional _S/_M after it (the game's file names are "<name>-Autosave_M")
inline bool wk_is_autosave(std::string slot) { wk_strip_sm(slot); return wk_ends_ci(slot, "-autosave"); }

// slot name (UTF-8) -> key. Empty in, empty out. Order: _S/_M, then -Autosave, then _S/_M again (old "Run1_S-Autosave" form).
inline std::string wk_clean(std::string s)
{
    wk_strip_sm(s);
    if (wk_ends_ci(s, "-autosave")) { s.resize(s.size() - 9); wk_strip_sm(s); }
    std::string o;
    static const char* hex = "0123456789ABCDEF";
    for (unsigned char c : s)
    {
        if (c >= 'A' && c <= 'Z') c = static_cast<unsigned char>(c + 32);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '.' || c == '-') o += static_cast<char>(c);
        else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
    }
    return o;
}

struct WkState { int gen = 0; int ready = 0; std::string key; };   // key empty = unknown

// each returns true when the triple changed (caller rewrites the file)
inline bool wk_new_game(WkState& s) { s.key = "_new"; s.ready = 1; ++s.gen; return true; }
inline bool wk_load_begin(WkState& s, const std::string& slot) { s.ready = 0; ++s.gen; if (!slot.empty()) s.key = wk_clean(slot); return true; }
// slot_fallback = DMSGameSubsystem.LoadingSlotName, used only when the load hook gave no key
inline bool wk_finalize(WkState& s, const std::string& slot_fallback)
{
    if (s.key.empty() && !slot_fallback.empty()) s.key = wk_clean(slot_fallback);
    s.ready = s.key.empty() ? 0 : 1;
    return true;
}
// first non-autosave save of a new game names the key
inline bool wk_save(WkState& s, const std::string& name)
{
    if (s.key != "_new" || name.empty() || wk_is_autosave(name)) return false;
    s.key = wk_clean(name); ++s.gen; return true;
}
inline std::string wk_line(const WkState& s) { return std::to_string(s.gen) + "\t" + std::to_string(s.ready) + "\t" + s.key + "\n"; }
