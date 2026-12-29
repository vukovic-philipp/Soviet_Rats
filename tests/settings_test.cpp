// UI-02, UI-05: the settings file and the keys.
#include "lang.hpp"
#include "settings.hpp"
#include "test.hpp"

using namespace rats::client;
namespace input = spaghetti::input;

int main() {
    Settings a;
    a.name = "Olga";
    a.address = "yard.example:1234";
    a.volume[VolEngines] = 3;
    a.mouse = 8;
    a.invert = a.fullscreen = true;
    a.vsync = a.outlines = a.help = false;
    a.samples = 8;
    a.shadows = 0;
    a.view_width = 9;
    rebind(&a, KeyUse, input::key(SDL_SCANCODE_F));
    // UI-05: names of keys: AZERTY and Cyrillic letters stay, a stray accent does not
    CHECK(key_label("Q", "A") == "A" && key_label("L", "\xD0\x94") == "\xD0\x94" && key_label("L", "") == "L");
    CHECK(key_label("L", "\xC4\xB9") == "L" && key_label("E", "\xC3\x89") == "E" && key_label("2", "\xC3\x89") == "\xC3\x89");
    rebind(&a, KeyBeacon, input::mouse_button(4));
    set_language(Lang::German);
    const std::string text = settings_text(a);
    set_language(Lang::English);

    // there and back
    Settings b;
    settings_parse(text, &b);
    CHECK(language() == Lang::German);
    CHECK(settings_text(b) == text);
    CHECK(b.name == "Olga" && b.address == "yard.example:1234" && b.volume[VolEngines] == 3 && b.volume[VolSignals] == 10);
    CHECK(b.keys[KeyUse].code == SDL_SCANCODE_F && b.keys[KeyBeacon].type == input::SourceType::MouseButton && b.keys[KeyBeacon].code == 4);
    set_language(Lang::English);

    // written by hand, by somebody in a hurry
    Settings c;
    settings_parse("# name = Nobody\r\n  mouse=99\r\nname =   A name that is much too long  \nvolume.engines = loud\nvolume.signals = -4\nantialiasing = 7\n"
                   "language = xx\nkey.use = Banana\nkey.jump = Escape\nkey.nonsense = A\nshadows = 3 \ninvert = yes\n=\nview\n[section]\n\n", &c);
    CHECK(c.mouse == 10 && c.name == "A name that is " && c.volume[VolEngines] == 10 && c.volume[VolSignals] == 0 && c.samples == 4 && c.shadows == 3 && c.invert);
    CHECK(language() == Lang::English && c.keys[KeyUse].code == SDL_SCANCODE_E && c.keys[KeyJump].code == SDL_SCANCODE_SPACE && c.view_width == 5);

    // a taken key changes places
    Settings d;
    rebind(&d, KeyUse, input::key(SDL_SCANCODE_R));
    CHECK(d.keys[KeyUse].code == SDL_SCANCODE_R && d.keys[KeyRotate].code == SDL_SCANCODE_E);
    rebind(&d, KeyUse, input::key(SDL_SCANCODE_R));                   // the same one again
    CHECK(d.keys[KeyUse].code == SDL_SCANCODE_R && d.keys[KeyRotate].code == SDL_SCANCODE_E);

    // the texts name the keys that are set
    input::Input in{};
    bind_inputs(&in, Settings{});
    CHECK(with_keys("WASD drive   [E] get out") == "WASD drive   [E] get out");
    rebind(&d, KeyJump, input::key(SDL_SCANCODE_X));
    rebind(&d, KeyForward, input::key(SDL_SCANCODE_UP));
    rebind(&d, KeyGrab, input::key(SDL_SCANCODE_G));
    bind_inputs(&in, d);
    CHECK(with_keys("[E] sign   [R] turn   [LMB] grab   [RMB] throw") == "[R] sign   [E] turn   [G] grab   [RMB] throw");
    CHECK(with_keys("W/S lower   Shift+W/S extend   Space/Ctrl hook") == "Up/S lower   Shift+Up/S extend   X/Ctrl hook");
    CHECK(with_keys("Spaces and Leertaste") == "Spaces and X" && with_keys("WASD fahren") == "Up/A/S/D fahren");
    int use = 0;
    for (const auto& bound : in.action_bindings) use += bound.action == ActUse && bound.src.type == input::SourceType::Key && bound.src.code == SDL_SCANCODE_R;
    CHECK(use == 1);

    settings_reset(&a);
    CHECK(a.name == "Olga" && a.address == "yard.example:1234" && a.mouse == 5 && a.samples == 4 && a.keys[KeyUse].code == SDL_SCANCODE_E);
    return TEST_RESULT();
}
