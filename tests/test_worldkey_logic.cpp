// FILE: tests/test_worldkey_logic.cpp
// WHAT: native unit test for msc_worldkey_logic.hpp (key cleaning + state machine). Pure C++. RUN: scripts\test-native.ps1.
#include <cstdio>
#include "msc_worldkey_logic.hpp"
static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
int main()
{
    CHECK(wk_clean("My Save-Autosave") == "my save");
    CHECK(wk_clean("My Save-AUTOSAVE") == "my save");
    CHECK(wk_clean("Run1_S") == "run1");
    CHECK(wk_clean("Run1_M") == "run1");
    CHECK(wk_clean("Run1_S-Autosave") == "run1");
    CHECK(wk_clean("Let's play post mods-Autosave_M") == "let%27s play post mods");
    CHECK(wk_clean("Let's play post mods_M") == "let%27s play post mods");
    CHECK(wk_clean("Let's play post mods") == "let%27s play post mods");
    CHECK(wk_clean("Slot-Autosave") == "slot");
    CHECK(wk_is_autosave("Slot-Autosave_S") && !wk_is_autosave("Slot_S"));
    CHECK(wk_clean("a/b:c") == "a%2Fb%3Ac");
    CHECK(wk_clean("Caf\xC3\xA9") == "caf%C3%A9");
    CHECK(wk_clean("x_y.z-1") == "x_y.z-1");
    CHECK(wk_clean("") == "");
    WkState s;
    wk_new_game(s); CHECK(s.key == "_new" && s.ready == 1 && s.gen == 1);
    CHECK(!wk_save(s, "Base-Autosave")); CHECK(s.key == "_new");
    CHECK(wk_save(s, "Base")); CHECK(s.key == "base" && s.gen == 2);
    CHECK(!wk_save(s, "Other"));   // key no longer _new
    wk_load_begin(s, "Other_S"); CHECK(s.ready == 0 && s.gen == 3 && s.key == "other");
    wk_finalize(s, ""); CHECK(s.ready == 1 && s.gen == 3);
    WkState t; wk_load_begin(t, ""); wk_finalize(t, "Slot2-Autosave"); CHECK(t.key == "slot2" && t.ready == 1);
    WkState u; wk_load_begin(u, ""); wk_finalize(u, ""); CHECK(u.ready == 0);
    CHECK(wk_line(s) == "3\t1\tother\n");
    std::printf(g_fail ? "FAILED %d\n" : "OK worldkey logic\n", g_fail);
    return g_fail ? 1 : 0;
}
