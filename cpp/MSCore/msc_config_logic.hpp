// FILE: cpp/MSCore/msc_config_logic.hpp
// WHAT: pure logic of Mods/MSCore/config.json: strict JSON-subset parser, option table, effective-value resolver (doc > old marker txt > default), canonical JSON writer. No game headers.
// USED BY: dllmain.cpp (config load + refund_file_switch), tests/test_config_logic.cpp.
#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace
{
    // kv: dotted path -> value text ("true"/"false"/number text/string content/"null"); ty: 'b' bool, 's' string, 'n' number, 'z' null
    struct CfgDoc { std::map<std::string, std::string> kv; std::map<std::string, char> ty; };
    enum CfgKind { CK_MOD, CK_DEV, CK_EVAL, CK_REDIRECT };
    struct CfgOpt { const char* key; const char* marker; int kind; };
    const CfgOpt kCfgOpts[] = {
        {"modules.combat", "combat_off.txt", CK_MOD},
        {"modules.floaters", "floaters_off.txt", CK_MOD},
        {"modules.estations", "estations_off.txt", CK_MOD},
        {"modules.ballistics", "ballistics_off.txt", CK_MOD},
        {"modules.stshield", "stshield_off.txt", CK_MOD},
        {"modules.strafe", "strafe_off.txt", CK_MOD},
        {"modules.threat", "threat_off.txt", CK_MOD},
        {"modules.designer_guard", "designer_guard_off.txt", CK_MOD},
        {"modules.nullcls_guard", "nullcls_guard_off.txt", CK_MOD},
        {"modules.memwatch", "memwatch_off.txt", CK_MOD},
        {"modules.memprof", "memprof_off.txt", CK_MOD},
        {"modules.memfix", "memfix_off.txt", CK_MOD},
        {"modules.ghost_dock", "ship_ghost_dock_off.txt", CK_MOD},
        {"modules.jump_cancel", "jump_cancel_off.txt", CK_MOD},
        {"modules.ghost_resync", "ghost_resync_off.txt", CK_MOD},
        {"dev.eval", "deveval_on.txt", CK_EVAL},
        {"dev.strafe_probe", "strafe_probe_on.txt", CK_DEV},
        {"dev.weapons_probe", "weapons_probe.txt", CK_DEV},
        {"dev.debug_probes", "debug_probes.txt", CK_DEV},
        {"dev.combat_fire_console", "combat_fire_console.txt", CK_DEV},
        {"dev.refund_probe", "refund_probe.txt", CK_DEV},
        {"refund_redirect", "refund_redirect_on.txt", CK_REDIRECT},
    };

    struct CfgParser
    {
        const std::string& s;
        size_t p;
        std::string err;
        static bool dig(char c) { return c >= '0' && c <= '9'; }
        bool fail(const char* m) { if (err.empty()) err = m; return false; }
        void ws() { while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\r' || s[p] == '\n')) ++p; }
        void put(CfgDoc& d, const std::string& path, const std::string& v, char t) { d.kv[path] = v; d.ty[path] = t; }
        bool str(std::string& out)
        {
            if (p >= s.size() || s[p] != '"') return fail("expected string");
            ++p;
            while (p < s.size() && s[p] != '"')
            {
                char c = s[p++];
                if (c == '\\')
                {
                    if (p >= s.size()) return fail("bad escape");
                    char e = s[p++];
                    if (e == '"') c = '"';
                    else if (e == '\\') c = '\\';
                    else if (e == '/') c = '/';
                    else if (e == 'n') c = '\n';
                    else if (e == 't') c = '\t';
                    else return fail("bad escape");
                }
                out += c;
            }
            if (p >= s.size()) return fail("unterminated string");
            ++p;
            return true;
        }
        bool number(const std::string& path, CfgDoc& d)
        {
            size_t b = p;
            if (s[p] == '-') ++p;
            size_t n0 = p;
            while (p < s.size() && dig(s[p])) ++p;
            if (p == n0) return fail("bad number");
            if (p < s.size() && s[p] == '.')
            {
                ++p;
                size_t f = p;
                while (p < s.size() && dig(s[p])) ++p;
                if (p == f) return fail("bad number");
            }
            if (p < s.size() && (s[p] == 'e' || s[p] == 'E'))
            {
                ++p;
                if (p < s.size() && (s[p] == '+' || s[p] == '-')) ++p;
                size_t e = p;
                while (p < s.size() && dig(s[p])) ++p;
                if (p == e) return fail("bad number");
            }
            put(d, path, s.substr(b, p - b), 'n');
            return true;
        }
        bool value(const std::string& path, CfgDoc& d)
        {
            ws();
            if (p >= s.size()) return fail("unexpected end");
            char c = s[p];
            if (c == '{') return object(path, d);
            if (c == '"') { std::string v; if (!str(v)) return false; put(d, path, v, 's'); return true; }
            if (s.compare(p, 4, "true") == 0) { p += 4; put(d, path, "true", 'b'); return true; }
            if (s.compare(p, 5, "false") == 0) { p += 5; put(d, path, "false", 'b'); return true; }
            if (s.compare(p, 4, "null") == 0) { p += 4; put(d, path, "null", 'z'); return true; }
            if (c == '-' || dig(c)) return number(path, d);
            return fail("unexpected token");
        }
        bool object(const std::string& path, CfgDoc& d)
        {
            ++p;
            ws();
            if (p < s.size() && s[p] == '}') { ++p; return true; }
            for (;;)
            {
                ws();
                std::string k;
                if (!str(k)) return false;
                ws();
                if (p >= s.size() || s[p] != ':') return fail("expected ':'");
                ++p;
                if (!value(path.empty() ? k : path + "." + k, d)) return false;
                ws();
                if (p < s.size() && s[p] == ',') { ++p; continue; }
                if (p < s.size() && s[p] == '}') { ++p; return true; }
                return fail("expected ',' or '}'");
            }
        }
    };

    // strict subset: one top-level object, nested objects, strings, numbers, true/false/null. Arrays, trailing garbage -> false. Optional UTF-8 BOM.
    inline bool cfg_parse(const std::string& text, CfgDoc& out, std::string& err)
    {
        out = CfgDoc();
        CfgParser ps{text, text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? size_t(3) : size_t(0), std::string()};
        ps.ws();
        bool ok = ps.p < text.size() && text[ps.p] == '{' && ps.object("", out);
        if (ok)
        {
            ps.ws();
            if (ps.p != text.size()) ok = ps.fail("trailing garbage");
        }
        else if (ps.err.empty()) ps.fail("expected object");
        err = ps.err;
        return ok;
    }

    // Per key: doc value with right type wins; else old marker txt; else default. Fills eff for every key. Returns count of doc values ignored (wrong type/value).
    inline int cfg_effective(const CfgDoc* doc, const std::function<bool(const std::string&)>& has_marker, std::map<std::string, std::string>& eff)
    {
        int ignored = 0;
        for (const CfgOpt& o : kCfgOpts)
        {
            bool done = false;
            if (doc)
            {
                auto t = doc->ty.find(o.key);
                if (t != doc->ty.end())
                {
                    const std::string& val = doc->kv.at(o.key);
                    bool ok = o.kind == CK_REDIRECT ? (t->second == 's' && (val == "bpu_only" || val == "always")) : t->second == 'b';
                    if (ok) { eff[o.key] = val; done = true; }
                    else ++ignored;
                }
            }
            if (done) continue;
            bool on = false;
            if (o.kind == CK_MOD) on = !has_marker(o.marker);
            else if (o.kind == CK_DEV) on = has_marker(o.marker);
            else if (o.kind == CK_EVAL) on = has_marker("deveval_on.txt") && !has_marker("deveval_off.txt");
            else eff[o.key] = has_marker(o.marker) ? "always" : "bpu_only";
            if (o.kind != CK_REDIRECT) eff[o.key] = on ? "true" : "false";
        }
        return ignored;
    }

    inline std::string cfg_join(const std::vector<std::string>& v)
    {
        std::string r;
        for (size_t i = 0; i < v.size(); ++i) r += "    " + v[i] + (i + 1 < v.size() ? ",\n" : "");
        return r;
    }

    // Canonical file text. eff must come from cfg_effective (missing keys skipped).
    inline std::string cfg_to_json(const std::map<std::string, std::string>& eff)
    {
        std::vector<std::string> mods, dev;
        std::string redir = "bpu_only";
        for (const CfgOpt& o : kCfgOpts)
        {
            auto it = eff.find(o.key);
            if (it == eff.end()) continue;
            std::string leaf = std::string(o.key).substr(std::string(o.key).find('.') + 1);
            if (o.kind == CK_MOD) mods.push_back("\"" + leaf + "\": " + it->second);
            else if (o.kind == CK_REDIRECT) redir = it->second;
            else dev.push_back("\"" + leaf + "\": " + it->second);
        }
        return "{\n  \"version\": 1,\n  \"modules\": {\n" + cfg_join(mods) + "\n  },\n  \"refund_redirect\": \"" + redir + "\",\n  \"dev\": {\n" + cfg_join(dev) + "\n  }\n}\n";
    }

    // Parse text (config.json as read back from disk) and check it holds every effective value: eff exactly, no wrong-type key. Markers not consulted.
    inline bool cfg_matches(const std::string& text, const std::map<std::string, std::string>& eff)
    {
        CfgDoc doc;
        std::string err;
        if (!cfg_parse(text, doc, err)) return false;
        std::map<std::string, std::string> back;
        const std::function<bool(const std::string&)> none = [](const std::string&) { return false; };
        return cfg_effective(&doc, none, back) == 0 && back == eff;
    }

    // Old option txt now held by config.json (call only after cfg_matches passed): every kCfgOpts marker present, refund_redirect_on.txt only when eff is "always", deveval_off.txt with dev.eval.
    inline std::vector<std::string> markers_to_delete(const std::map<std::string, std::string>& eff, const std::function<bool(const std::string&)>& has_marker)
    {
        std::vector<std::string> out;
        for (const CfgOpt& o : kCfgOpts)
        {
            auto it = eff.find(o.key);
            if (it == eff.end()) continue;
            if (o.kind == CK_REDIRECT && it->second != "always") continue;
            if (has_marker(o.marker)) out.push_back(o.marker);
            if (o.kind == CK_EVAL && has_marker("deveval_off.txt")) out.push_back("deveval_off.txt");
        }
        return out;
    }
}
