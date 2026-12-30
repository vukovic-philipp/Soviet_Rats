// UI-03: every text of the interface exists in every language and can be drawn and formatted.
#include <cstring>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "lang.hpp"
#include "rules.hpp"
#include "settings.hpp"
#include "test.hpp"

using namespace rats;
using namespace rats::client;

namespace {
    std::string placeholders(const std::string& s) {
        std::string out;
        for (size_t i = 0; i + 1 < s.size(); i++)
            if (s[i] == '%') out += s[++i];
        return out;
    }

    // Letters the font atlas holds (font.hpp); -1 for broken UTF-8.
    bool drawable(const std::string& s) {
        for (size_t i = 0; i < s.size();) {
            const unsigned char c = (unsigned char)s[i];
            const int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 0;
            if (!n || i + size_t(n) > s.size()) return false;
            uint32_t cp = n == 1 ? c : n == 2 ? c & 31u : c & 15u;
            for (int k = 1; k < n; k++) cp = cp << 6 | ((unsigned char)s[i + size_t(k)] & 63u);
            i += size_t(n);
            if (!(cp == '\n' || (cp >= 32 && cp < 0x180) || (cp >= 0x218 && cp <= 0x21B) || (cp >= 0x400 && cp < 0x460) || (cp >= 0x2010 && cp < 0x2030) || cp == 0x2116)) return false;
        }
        return true;
    }

    std::set<std::string> known, counted;

    void want(const std::string& text, const char* where) {
        if (known.contains(text)) return;
        std::fprintf(stderr, "%s: no translation for \"%s\"\n", where, text.c_str());
        g_failures++;
    }

    // The string literals after `at` (adjacent ones joined), or false if there is none.
    bool literal(const std::string& code, size_t* at, std::string* out) {
        out->clear();
        bool any = false;
        for (;;) {
            while (*at < code.size() && std::strchr(" \n\r\t", code[*at])) ++*at;
            if (*at >= code.size() || code[*at] != '"') return any;
            any = true;
            for (++*at; code[*at] != '"'; ++*at) {
                if (code[*at] != '\\') { *out += code[*at]; continue; }
                ++*at;
                *out += code[*at] == 'n' ? '\n' : code[*at];
            }
            ++*at;
        }
    }

    // Everything the sources pass to tr() and trn() as a literal.
    int scan(const char* file) {
        std::ifstream in(std::string(RATS_SOURCE) + "/" + file, std::ios::binary);
        std::stringstream all;
        all << in.rdbuf();
        const std::string code = all.str();
        int found = 0;
        std::string text;
        for (size_t at = 0; (at = code.find("tr(", at)) != std::string::npos;) {
            const bool word = at == 0 || !(std::isalnum((unsigned char)code[at - 1]) || code[at - 1] == '_');
            at += 3;
            if (word && literal(code, &at, &text)) { want(text, file); found++; }
        }
        for (size_t at = 0; (at = code.find("trn(", at)) != std::string::npos;) {
            at = code.find('"', at);
            if (at == std::string::npos) break;
            CHECK(literal(code, &at, &text));
            if (!counted.contains(text)) { std::fprintf(stderr, "%s: no plural for \"%s\"\n", file, text.c_str()); g_failures++; }
            found++;
        }
        for (const char* mark : {"problem = \"", "message = \"", "reject(h, from, \""})
            for (size_t at = 0; (at = code.find(mark, at)) != std::string::npos;) {
                at += std::strlen(mark) - 1;
                if (literal(code, &at, &text)) { want(text, file); found++; }
            }
        return found;
    }
}

int main() {
    for (const Text& t : texts()) {
        CHECK(known.insert(t.in[0]).second);                        // once only
        for (const char* s : t.in) {
            const bool good = s && *s && drawable(s) && placeholders(s) == placeholders(t.in[0]);
            if (!good) std::fprintf(stderr, "bad text: %s -> %s\n", t.in[0], s ? s : "(missing)");
            CHECK(good);
        }
    }
    for (const Counted& c : counted_texts()) {
        CHECK(counted.insert(c.one).second);
        for (const auto& forms : c.in)
            for (const char* s : forms) CHECK(s && drawable(s) && placeholders(s) == "d");
    }

    CHECK(scan("game/client/hud.cpp") > 100);
    CHECK(scan("game/client/app.cpp") > 0);
    CHECK(scan("game/net/session.cpp") > 3);
    CHECK(scan("game/client/userdata.cpp") > 0);
    CHECK(scan("game/client/settings.cpp") > 1);
    for (int k = 0; k < KeyCount; k++) want(key_info(k).name, "key");
    for (const Contract& c : contracts()) { want(c.name, "contract"); want(c.order, "contract"); want(category_name(c.category), "category"); }
    for (const char* text : order_texts()) want(text, "generated contract");
    for (int i = 0; i < int(Land::Count); i++) want(land_info(Land(i)).name, "land");
    for (int i = 0; i < int(Kind::Count); i++) want(kind_name(Kind(i)), "thing");
    for (int i = 0; i < tune::VEHICLE_KINDS; i++) want(vehicle_name(VehicleKind(i)), "vehicle");
    for (const Machine& m : machines()) { want(m.name, "machine"); want(m.text, "machine"); }

    CHECK(std::string(tr("Back")) == "Back" && trn(1, "%d wall", "%d walls") == "1 wall" && trn(2, "%d wall", "%d walls") == "2 walls");
    set_language(Lang::German);
    CHECK(std::string(tr("Back")) == "Zurück" && std::string(tr("no such text")) == "no such text");
    set_language(Lang::Russian);
    for (const auto& [n, s] : {std::pair{1, "1 стена"}, {3, "3 стены"}, {5, "5 стен"}, {11, "11 стен"}, {12, "12 стен"}, {21, "21 стена"}, {22, "22 стены"}, {111, "111 стен"}})
        CHECK(trn(n, "%d wall", "%d walls") == s);
    set_language(Lang::Romanian);
    for (const auto& [n, s] : {std::pair{1, "1 perete"}, {2, "2 pereți"}, {19, "19 pereți"}, {20, "20 de pereți"}, {101, "101 pereți"}, {120, "120 de pereți"}})
        CHECK(trn(n, "%d wall", "%d walls") == s);
    Lang l = Lang::English;
    CHECK(language_from("fr", &l) && l == Lang::French && !language_from("xx", &l));
    return TEST_RESULT();
}
