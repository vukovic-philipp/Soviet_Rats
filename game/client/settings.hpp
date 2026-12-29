#pragma once
// UI-02: everything the player can set, and its text form (userData/settings.cfg). No window, no files: tests can check it.
#include <string>

#include <spaghetti/input.hpp>

#include "tuning.hpp"

namespace rats::client {
    namespace input = spaghetti::input;

    enum Action {
        ActJump, ActSprint, ActGrab, ActThrow, ActUse, ActRotate, ActDown, ActRespawn, ActMenu, ActHelp,
        ActUp, ActLeft, ActRight, ActAccept, ActMenuDown, ActPaste, ActBeacon, ActHorn
    };
    enum Axis { AxMoveX, AxMoveY, AxLookX, AxLookY };

    // UI-01: what the player can turn down on its own. Everything scales the others.
    enum Volume { VolEverything, VolEngines, VolMachines, VolSignals, VolEffects, VolSurroundings, VolCount };

    // UI-05: the keys that can be changed.
    enum Key {
        KeyForward, KeyBack, KeyLeft, KeyRight, KeyJump, KeySprint, KeyGrab, KeyThrow, KeyUse, KeyRotate, KeyDown, KeyBeacon, KeyHorn, KeyRespawn, KeyHelp, KeyCount
    };
    struct KeyInfo {
        const char* id;                // in the file
        const char* name;              // on the screen
        input::Source standard;
        int action;                    // -1: a direction to walk
    };
    const KeyInfo& key_info(int key);
    // What to call a key: the letter printed on it, unless that is only an accent left over from another key.
    std::string key_label(const std::string& place, const std::string& printed);

    constexpr int SHADOW_STEPS = 4;    // off, low, medium, high

    struct Settings {
        std::string name = "Comrade";
        std::string address = "127.0.0.1";
        int volume[VolCount] = {10, 10, 10, 10, 10, 10};   // steps of ten percent
        int mouse = 5;                 // speed in steps of 20 %
        bool invert = false;           // mouse and stick: up is down
        bool help = true;              // the card with the steps is open at the start
        bool fullscreen = false;
        bool vsync = true;
        int samples = 4;               // anti-aliasing: 1, 2, 4 or 8
        int shadows = 2;               // 0 off .. 3 high
        bool outlines = true;
        int view_width = 5;                // 1..10: width of the view, see view_degrees
        input::Source keys[KeyCount];

        Settings();
    };
    inline float view_degrees(int view) { return 72.0f + float(view - 5) * 4.0f; }

    std::string settings_text(const Settings& s);                   // with the language in use
    void settings_parse(const std::string& text, Settings* s);      // also sets the language; keeps what the text does not mention
    void settings_reset(Settings* s);                               // all but name, address and language

    // Gives the key a new source. Whoever had it gets the old one, so that nothing is left without a key.
    void rebind(Settings* s, int key, input::Source source);
    std::string source_name(input::Source s);                       // "E", "Space", "Mouse 4"
    void bind_inputs(input::Input* in, const Settings& s);
    // Texts are written with the usual keys ("[E] sign", "A/D swing"); this puts in the ones that are set.
    std::string with_keys(const std::string& text);
}
