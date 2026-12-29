#include "settings.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>

#include "lang.hpp"

namespace rats::client {
    using input::Source;
    using input::SourceType;

    namespace {
        const char* const VOLUME_IDS[VolCount] = {"everything", "engines", "machines", "signals", "effects", "surroundings"};

        struct Word { std::string from, to; };
        std::vector<Word> g_words;     // what with_keys replaces; empty with the usual keys

        bool same(Source a, Source b) { return a.type == b.type && a.code == b.code; }

        std::string trimmed(const std::string& s) {
            const size_t a = s.find_first_not_of(" \t\r"), b = s.find_last_not_of(" \t\r");
            return a == std::string::npos ? "" : s.substr(a, b - a + 1);
        }

        // In the file: the place of a key on the keyboard, whatever is printed on it.
        std::string source_id(Source s) {
            if (s.type == SourceType::MouseButton) return "Mouse " + std::to_string(s.code);
            return SDL_GetScancodeName(SDL_Scancode(s.code));
        }
        bool source_from(const std::string& id, Source* out) {
            if (id.rfind("Mouse ", 0) == 0) {
                const int button = std::atoi(id.c_str() + 6);
                if (button < 1 || button > 8) return false;
                *out = input::mouse_button(button);
                return true;
            }
            const SDL_Scancode code = SDL_GetScancodeFromName(id.c_str());
            if (code == SDL_SCANCODE_UNKNOWN || code == SDL_SCANCODE_ESCAPE) return false;
            *out = input::key(code);
            return true;
        }

        void learn_words(const Settings& s) {
            g_words.clear();
            const auto name = [&](int k) { return source_name(s.keys[k]); };
            // other key, or another letter printed on it (AZERTY)
            const auto moved = [&](int k) { return !same(s.keys[k], key_info(k).standard); };
            const auto differs = [&](int k) { return moved(k) || name(k) != SDL_GetScancodeName(SDL_Scancode(key_info(k).standard.code)); };
            const auto add = [](std::initializer_list<const char*> from, const std::string& to) { for (const char* f : from) g_words.push_back({f, to}); };
            const std::string f = name(KeyForward), b = name(KeyBack), l = name(KeyLeft), r = name(KeyRight);
            if (differs(KeyForward) || differs(KeyBack)) add({"W/S"}, f + "/" + b);
            if (differs(KeyLeft) || differs(KeyRight)) add({"A/D"}, l + "/" + r);
            if (differs(KeyForward) || differs(KeyBack) || differs(KeyLeft) || differs(KeyRight)) {
                const bool letters = f.size() == 1 && b.size() == 1 && l.size() == 1 && r.size() == 1;
                add({"WASD"}, letters ? f + l + b + r : f + "/" + l + "/" + b + "/" + r);
            }
            if (moved(KeyJump)) add({"Space", "Leertaste", "Espace", "Пробел", "Spațiu"}, name(KeyJump));
            if (moved(KeySprint)) add({"Shift", "Umschalt", "Maj"}, name(KeySprint));
            if (moved(KeyDown)) add({"Ctrl", "Strg"}, name(KeyDown));
            if (moved(KeyGrab)) add({"[LMB]", "[LMT]", "[clic g.]", "[clic st.]", "[ЛКМ]"}, "[" + name(KeyGrab) + "]");
            if (moved(KeyThrow)) add({"[RMB]", "[RMT]", "[clic d.]", "[clic dr.]", "[ПКМ]"}, "[" + name(KeyThrow) + "]");
            if (differs(KeyUse)) add({"[E]"}, "[" + name(KeyUse) + "]");
            if (differs(KeyRotate)) add({"[R]"}, "[" + name(KeyRotate) + "]");
            if (differs(KeyBeacon)) add({"[L]"}, "[" + name(KeyBeacon) + "]");
            if (differs(KeyHorn)) add({"[H]"}, "[" + name(KeyHorn) + "]");
            if (moved(KeyRespawn)) add({"[F5]"}, "[" + name(KeyRespawn) + "]");
            if (moved(KeyRespawn)) add({"F5"}, name(KeyRespawn));
            if (moved(KeyHelp)) add({"F1"}, name(KeyHelp));
        }
    }

    const KeyInfo& key_info(int key) {
        using namespace input;
        static const KeyInfo list[KeyCount] = {
            {"forward", "Forward", input::key(SDL_SCANCODE_W), -1}, {"back", "Backward", input::key(SDL_SCANCODE_S), -1},
            {"left", "Left", input::key(SDL_SCANCODE_A), -1}, {"right", "Right", input::key(SDL_SCANCODE_D), -1},
            {"jump", "Jump, brake, hook up", input::key(SDL_SCANCODE_SPACE), ActJump}, {"sprint", "Run", input::key(SDL_SCANCODE_LSHIFT), ActSprint},
            {"grab", "Grab, let go, hook", mouse_button(SDL_BUTTON_LEFT), ActGrab}, {"throw", "Throw, vehicle tool", mouse_button(SDL_BUTTON_RIGHT), ActThrow},
            {"use", "Use, get in and out", input::key(SDL_SCANCODE_E), ActUse}, {"rotate", "Turn the load", input::key(SDL_SCANCODE_R), ActRotate},
            {"down", "Hook down", input::key(SDL_SCANCODE_LCTRL), ActDown}, {"beacon", "Beacon", input::key(SDL_SCANCODE_L), ActBeacon},
            {"horn", "Horn", input::key(SDL_SCANCODE_H), ActHorn},
            {"respawn", "Respawn, tow home", input::key(SDL_SCANCODE_F5), ActRespawn}, {"help", "Help", input::key(SDL_SCANCODE_F1), ActHelp}};
        return list[key];
    }

    Settings::Settings() {
        for (int k = 0; k < KeyCount; k++) keys[k] = key_info(k).standard;
    }

    std::string settings_text(const Settings& s) {
        std::ostringstream out;
        out << "# Soviet Rats: settings. Read at the start, written whenever something changes.\n"
            << "name = " << s.name << "\naddress = " << s.address << "\nlanguage = " << language_code(language()) << "\nhelp = " << s.help << "\n\n";
        for (int i = 0; i < VolCount; i++) out << "volume." << VOLUME_IDS[i] << " = " << s.volume[i] << "\n";
        out << "\nfullscreen = " << s.fullscreen << "\nvsync = " << s.vsync << "\nantialiasing = " << s.samples << "\nshadows = " << s.shadows
            << "\noutlines = " << s.outlines << "\nview = " << s.view_width << "\n\nmouse = " << s.mouse << "\ninvert = " << s.invert << "\n";
        for (int k = 0; k < KeyCount; k++) out << "key." << key_info(k).id << " = " << source_id(s.keys[k]) << "\n";
        return out.str();
    }

    void settings_parse(const std::string& text, Settings* s) {
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);) {
            const size_t eq = line.find('=');
            if (eq == std::string::npos || trimmed(line)[0] == '#') continue;
            const std::string key = trimmed(line.substr(0, eq)), value = trimmed(line.substr(eq + 1));
            if (value.empty()) continue;
            const auto number = [&](const char* id, int* out, int low, int high) {
                char* end = nullptr;
                const long v = std::strtol(value.c_str(), &end, 10);
                if (key == id && end != value.c_str()) *out = int(std::clamp(v, long(low), long(high)));
            };
            const auto flag = [&](const char* id, bool* out) { if (key == id) *out = value == "1" || value == "true" || value == "yes" || value == "on"; };
            const auto words = [&](size_t limit) {               // what the menu lets people type
                std::string t;
                for (char c : value) if (c >= 32 && c < 127 && t.size() < limit) t += c;
                return t;
            };
            if (key == "name" && !words(15).empty()) s->name = words(15);
            if (key == "address" && !words(40).empty()) s->address = words(40);
            if (Lang l; key == "language" && language_from(value, &l)) set_language(l);
            for (int i = 0; i < VolCount; i++) number((std::string("volume.") + VOLUME_IDS[i]).c_str(), &s->volume[i], 0, 10);
            number("mouse", &s->mouse, 1, 10);
            number("shadows", &s->shadows, 0, SHADOW_STEPS - 1);
            number("view", &s->view_width, 1, 10);
            number("antialiasing", &s->samples, 1, 8);
            while (s->samples & (s->samples - 1)) s->samples &= s->samples - 1;      // 1, 2, 4 or 8
            flag("help", &s->help);
            flag("invert", &s->invert);
            flag("fullscreen", &s->fullscreen);
            flag("vsync", &s->vsync);
            flag("outlines", &s->outlines);
            for (int k = 0; k < KeyCount; k++)
                if (Source src; key == std::string("key.") + key_info(k).id && source_from(value, &src)) s->keys[k] = src;
        }
    }

    void settings_reset(Settings* s) {
        Settings fresh;
        fresh.name = s->name;
        fresh.address = s->address;
        *s = fresh;
    }

    void rebind(Settings* s, int key, Source source) {
        for (Source& other : s->keys) if (same(other, source)) other = s->keys[key];
        s->keys[key] = source;
    }

    std::string key_label(const std::string& place, const std::string& printed) {
        if (printed.empty()) return place;
        // Windows adds a waiting accent to the next letter it is asked about: L came back as an accented L, which our
        // fonts do not even have. Accented Latin letters (U+00C0 to U+024F) are never what stands on the key of a plain one.
        const unsigned char lead = static_cast<unsigned char>(printed[0]);
        const bool letter = place.size() == 1 && place[0] >= 'A' && place[0] <= 'Z';
        return letter && lead >= 0xC3 && lead <= 0xC9 ? place : printed;
    }

    std::string source_name(Source s) {
        if (s.type == SourceType::MouseButton) {
            if (s.code == SDL_BUTTON_LEFT) return tr("LMB");
            if (s.code == SDL_BUTTON_RIGHT) return tr("RMB");
            return "Mouse " + std::to_string(s.code);
        }
        const std::string place = SDL_GetScancodeName(SDL_Scancode(s.code));
        if (place.size() != 1) return place;
        const std::string printed = SDL_GetKeyName(SDL_GetKeyFromScancode(SDL_Scancode(s.code), SDL_KMOD_NONE, false));
        return key_label(place, printed);
    }

    void bind_inputs(input::Input* in, const Settings& s) {
        using namespace input;
        in->action_bindings.clear();
        in->axis_bindings.clear();
        input_bind_axis_digital(in, AxMoveX, s.keys[KeyRight], s.keys[KeyLeft]);
        input_bind_axis_digital(in, AxMoveY, s.keys[KeyForward], s.keys[KeyBack]);
        input_bind_axis_analog(in, AxMoveX, SDL_GAMEPAD_AXIS_LEFTX);
        input_bind_axis_analog(in, AxMoveY, SDL_GAMEPAD_AXIS_LEFTY, -1.0f);
        input_bind_axis_analog(in, AxLookX, SDL_GAMEPAD_AXIS_RIGHTX);
        input_bind_axis_analog(in, AxLookY, SDL_GAMEPAD_AXIS_RIGHTY);
        for (int k = 0; k < KeyCount; k++) if (key_info(k).action >= 0) input_bind_action(in, key_info(k).action, s.keys[k]);

        const std::pair<int, SDL_GamepadButton> pad[] = {
            {ActJump, SDL_GAMEPAD_BUTTON_SOUTH}, {ActSprint, SDL_GAMEPAD_BUTTON_LEFT_STICK}, {ActUse, SDL_GAMEPAD_BUTTON_WEST},
            {ActRotate, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, {ActDown, SDL_GAMEPAD_BUTTON_EAST}, {ActBeacon, SDL_GAMEPAD_BUTTON_NORTH}, {ActHorn, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
            {ActRespawn, SDL_GAMEPAD_BUTTON_BACK}, {ActMenu, SDL_GAMEPAD_BUTTON_START}, {ActUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
            {ActMenuDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN}, {ActLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT}, {ActRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
            {ActAccept, SDL_GAMEPAD_BUTTON_SOUTH}};
        for (const auto& [action, button] : pad) input_bind_action(in, action, pad_button(button));
        input_bind_action(in, ActGrab, pad_axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
        input_bind_action(in, ActThrow, pad_axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
        // the menus always listen to these
        const std::pair<int, SDL_Scancode> fixed[] = {
            {ActMenu, SDL_SCANCODE_ESCAPE}, {ActUp, SDL_SCANCODE_UP}, {ActMenuDown, SDL_SCANCODE_DOWN}, {ActLeft, SDL_SCANCODE_LEFT},
            {ActRight, SDL_SCANCODE_RIGHT}, {ActPaste, SDL_SCANCODE_V}, {ActAccept, SDL_SCANCODE_RETURN}};
        for (const auto& [action, code] : fixed) input_bind_action(in, action, input::key(code));
        // C is a second key for down, as long as nothing else wants it
        const Source c = input::key(SDL_SCANCODE_C);
        if (std::none_of(std::begin(s.keys), std::end(s.keys), [&](Source k) { return same(k, c); })) input_bind_action(in, ActDown, c);
        learn_words(s);
    }

    std::string with_keys(const std::string& text) {
        if (g_words.empty()) return text;
        const auto letter = [](char c) { return (unsigned char)c >= 0x80 || std::isalnum((unsigned char)c); };
        std::string out;
        for (size_t at = 0; at < text.size();) {
            const Word* hit = nullptr;
            for (const Word& w : g_words) {
                if (text.compare(at, w.from.size(), w.from) != 0 || (hit && hit->from.size() >= w.from.size())) continue;
                const size_t end = at + w.from.size();
                if (w.from[0] != '[' && ((at > 0 && letter(text[at - 1])) || (end < text.size() && letter(text[end])))) continue;
                hit = &w;
            }
            if (hit) { out += hit->to; at += hit->from.size(); }
            else out += text[at++];
        }
        return out;
    }
}
