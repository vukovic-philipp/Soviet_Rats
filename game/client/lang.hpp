#pragma once
// UI-03: the languages of the interface. English texts are the keys; the simulation and the network only know English.
#include <string>
#include <vector>

namespace rats::client {
    enum class Lang { English, German, French, Russian, Romanian, Count };

    void set_language(Lang l);
    Lang language();
    const char* language_code(Lang l);                  // "en"
    const char* language_name(Lang l);                  // in the language itself
    bool language_from(const std::string& code, Lang* out);

    // The text in the chosen language; the English one if it is missing. printf placeholders stay in the same order.
    const char* tr(const char* english);
    inline std::string tr(const std::string& english) { return tr(english.c_str()); }
    // A counted thing: trn(3, "%d wall", "%d walls"). Knows the three forms of Russian and Romanian.
    std::string trn(int n, const char* one, const char* many);

    // for the test
    struct Text { const char* in[int(Lang::Count)]; };
    struct Counted { const char* one; const char* many; const char* in[int(Lang::Count)][3]; };   // one, few, many
    const std::vector<Text>& texts();
    const std::vector<Counted>& counted_texts();
}
