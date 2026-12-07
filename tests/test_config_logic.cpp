// FILE: tests/test_config_logic.cpp
// WHAT: native unit test for cpp/MSCore/msc_config_logic.hpp (config.json parse, option resolve, json write). Pure C++, no game headers.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <set>
#include <string>
#include <vector>
#include "msc_config_logic.hpp"

namespace fs = std::filesystem;

static int g_fail = 0;
static int g_run = 0;

#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_run;                                                                 \
        if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } \
    } while (0)

typedef std::function<bool(const std::string&)> Has;
static Has none() { return [](const std::string&) { return false; }; }
static Has having(std::set<std::string> s) { return [s](const std::string& f) { return s.count(f) > 0; }; }

static std::map<std::string, std::string> eff_of(const CfgDoc* d, const Has& h, int* ign = nullptr)
{
    std::map<std::string, std::string> e;
    int n = cfg_effective(d, h, e);
    if (ign) *ign = n;
    return e;
}

static CfgDoc parse_ok(const std::string& t, bool* ok)
{
    CfgDoc d;
    std::string err;
    *ok = cfg_parse(t, d, err);
    return d;
}

int main()
{
    // parse
    bool ok = false;
    CfgDoc d = parse_ok("{}", &ok);
    CHECK(ok && d.kv.empty());
    d = parse_ok("{\"modules\":{\"combat\":false,\"memfix\":true},\"dev\":{\"eval\":true}}", &ok);
    CHECK(ok);
    CHECK(d.kv["modules.combat"] == "false" && d.ty["modules.combat"] == 'b');
    CHECK(d.kv["modules.memfix"] == "true");
    CHECK(d.kv["dev.eval"] == "true" && d.ty["dev.eval"] == 'b');
    d = parse_ok("\xEF\xBB\xBF{\"version\":1}", &ok);
    CHECK(ok && d.kv["version"] == "1" && d.ty["version"] == 'n');
    d = parse_ok("{\"refund_redirect\":\"a\\\"b\\\\c\\/d\\ne\\tf\"}", &ok);
    CHECK(ok && d.kv["refund_redirect"] == "a\"b\\c/d\ne\tf" && d.ty["refund_redirect"] == 's');
    d = parse_ok("{\"dup\":{\"x\":true},\"dup\":{\"x\":false}}", &ok);
    CHECK(ok && d.kv["dup.x"] == "false");
    CfgDoc nd;
    std::string err;
    CHECK(cfg_parse("{\"x\":-1.5e3,\"y\":null}", nd, err) && nd.ty["x"] == 'n' && nd.ty["y"] == 'z' && err.empty());
    CHECK(!cfg_parse("{", nd, err) && !err.empty());
    CHECK(!cfg_parse("{\"a\":1,}", nd, err));
    CHECK(!cfg_parse("{\"a\":[1]}", nd, err));
    CHECK(!cfg_parse("[1]", nd, err));
    CHECK(!cfg_parse("{} x", nd, err));
    CHECK(!cfg_parse("{\"a\":tru}", nd, err));
    CHECK(!cfg_parse("{\"a\":\"\\q\"}", nd, err));
    CHECK(!cfg_parse("{\"a\":\"abc}", nd, err));
    CHECK(!cfg_parse("", nd, err));

    // effective: no doc, no markers
    int ign = -1;
    std::map<std::string, std::string> e = eff_of(nullptr, none(), &ign);
    CHECK(ign == 0 && e.size() == 22);
    CHECK(e["modules.combat"] == "true" && e["modules.ghost_dock"] == "true" && e["modules.memfix"] == "true");
    CHECK(e["modules.jump_cancel"] == "true");
    CHECK(e["modules.ghost_resync"] == "true");
    CHECK(e["dev.eval"] == "false" && e["dev.strafe_probe"] == "false" && e["dev.refund_probe"] == "false");
    CHECK(e["refund_redirect"] == "bpu_only");

    // old marker txt
    e = eff_of(nullptr, having({"combat_off.txt"}));
    CHECK(e["modules.combat"] == "false" && e["modules.floaters"] == "true");
    e = eff_of(nullptr, having({"ship_ghost_dock_off.txt"}));
    CHECK(e["modules.ghost_dock"] == "false");
    e = eff_of(nullptr, having({"jump_cancel_off.txt"}));
    CHECK(e["modules.jump_cancel"] == "false");
    e = eff_of(nullptr, having({"ghost_resync_off.txt"}));
    CHECK(e["modules.ghost_resync"] == "false");
    e = eff_of(nullptr, having({"deveval_on.txt"}));
    CHECK(e["dev.eval"] == "true");
    e = eff_of(nullptr, having({"deveval_on.txt", "deveval_off.txt"}));
    CHECK(e["dev.eval"] == "false");
    e = eff_of(nullptr, having({"refund_redirect_on.txt"}));
    CHECK(e["refund_redirect"] == "always");
    e = eff_of(nullptr, having({"strafe_probe_on.txt", "refund_probe.txt"}));
    CHECK(e["dev.strafe_probe"] == "true" && e["dev.refund_probe"] == "true");

    // doc beats marker, both directions
    d = parse_ok("{\"modules\":{\"combat\":true}}", &ok);
    e = eff_of(&d, having({"combat_off.txt"}), &ign);
    CHECK(e["modules.combat"] == "true" && ign == 0);
    d = parse_ok("{\"modules\":{\"combat\":false}}", &ok);
    e = eff_of(&d, none());
    CHECK(e["modules.combat"] == "false");
    d = parse_ok("{\"dev\":{\"eval\":true}}", &ok);
    e = eff_of(&d, having({"deveval_off.txt"}));
    CHECK(e["dev.eval"] == "true");
    d = parse_ok("{\"dev\":{\"eval\":false}}", &ok);
    e = eff_of(&d, having({"deveval_on.txt"}));
    CHECK(e["dev.eval"] == "false");
    d = parse_ok("{\"refund_redirect\":\"always\"}", &ok);
    e = eff_of(&d, none());
    CHECK(e["refund_redirect"] == "always");
    d = parse_ok("{\"refund_redirect\":\"bpu_only\"}", &ok);
    e = eff_of(&d, having({"refund_redirect_on.txt"}));
    CHECK(e["refund_redirect"] == "bpu_only");

    // wrong type / value -> ignored, counted
    d = parse_ok("{\"modules\":{\"combat\":\"false\"}}", &ok);
    e = eff_of(&d, none(), &ign);
    CHECK(ign == 1 && e["modules.combat"] == "true");
    d = parse_ok("{\"modules\":{\"combat\":\"false\"},\"refund_redirect\":true}", &ok);
    e = eff_of(&d, none(), &ign);
    CHECK(ign == 2 && e["refund_redirect"] == "bpu_only");
    d = parse_ok("{\"refund_redirect\":\"nope\"}", &ok);
    e = eff_of(&d, none(), &ign);
    CHECK(ign == 1 && e["refund_redirect"] == "bpu_only");

    // canonical json: write, re-read, same effective values
    d = parse_ok("{\"dev\":{\"strafe_probe\":true}}", &ok);
    e = eff_of(&d, having({"combat_off.txt"}));
    std::string js = cfg_to_json(e);
    CHECK(js.rfind("{\n  \"version\": 1,\n", 0) == 0);
    CHECK(js.find("\"combat\": false") != std::string::npos);
    CHECK(js.find("\"refund_redirect\": \"bpu_only\"") != std::string::npos);
    CHECK(js.find("\"strafe_probe\": true") != std::string::npos);
    CfgDoc d2;
    std::string e2;
    CHECK(cfg_parse(js, d2, e2) && e2.empty());
    CHECK(eff_of(&d2, none()) == e);
    CHECK(eff_of(&d2, none(), &ign) == e && ign == 0);

    // markers_to_delete + cfg_matches on real files in a temp dir
    const fs::path tdir = fs::temp_directory_path() / "msc_config_logic_test";
    std::error_code tec;
    fs::remove_all(tdir, tec);
    fs::create_directories(tdir, tec);
    const auto touch = [&tdir](const char* name) { std::ofstream(tdir / name) << "x"; };
    const Has indir = [&tdir](const std::string& f) { std::error_code fe; return fs::exists(tdir / f, fe); };
    CHECK(markers_to_delete(eff_of(nullptr, indir), indir).empty());
    touch("combat_off.txt");
    touch("deveval_on.txt");
    touch("deveval_off.txt");
    touch("refund_redirect_on.txt");
    touch("strafe_probe_on.txt");
    touch("combat_on.txt");   // not in the key map: never deleted
    const auto e_all = eff_of(nullptr, indir);
    std::vector<std::string> del = markers_to_delete(e_all, indir);
    std::set<std::string> ds(del.begin(), del.end());
    CHECK(del.size() == 5 && ds.count("combat_off.txt") && ds.count("deveval_on.txt") && ds.count("deveval_off.txt"));
    CHECK(ds.count("refund_redirect_on.txt") && ds.count("strafe_probe_on.txt") && !ds.count("combat_on.txt"));
    CfgDoc rd = parse_ok("{\"refund_redirect\":\"bpu_only\"}", &ok);
    std::vector<std::string> del2 = markers_to_delete(eff_of(&rd, indir), indir);
    CHECK(std::find(del2.begin(), del2.end(), "refund_redirect_on.txt") == del2.end());
    CHECK(std::find(del2.begin(), del2.end(), "combat_off.txt") != del2.end());

    // write, read back from disk, verify
    const std::string good = cfg_to_json(e_all);
    { std::ofstream(tdir / "config.json", std::ios::binary) << good; }
    std::string back;
    { std::ifstream f(tdir / "config.json", std::ios::binary); back.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()); }
    CHECK(cfg_matches(back, e_all));
    CHECK(!cfg_matches(good.substr(0, good.size() / 2), e_all));
    CHECK(!cfg_matches("", e_all));
    std::map<std::string, std::string> e_bad = e_all;
    e_bad["modules.combat"] = "true";   // e_all has combat false (combat_off.txt present)
    CHECK(!cfg_matches(good, e_bad));
    fs::remove_all(tdir, tec);

    std::printf("test_config_logic: %d passed, %d failed\n", g_run - g_fail, g_fail);
    return g_fail ? 1 : 0;
}
