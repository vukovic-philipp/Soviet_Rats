#pragma once
#include <cstdint>
#include <vector>

#include <SDL3/SDL.h>

// Action / axis input layer. Game code defines its own action and axis ids (small ints) and binds
// physical sources to them; it then only queries actions and never touches SDL.
namespace spaghetti::input {

    constexpr int MAX_ACTIONS = 32;
    constexpr int MAX_AXES = 8;

    enum class SourceType : uint8_t { None, Key, MouseButton, GamepadButton, GamepadAxis };

    struct Source {
        SourceType type = SourceType::None;
        int code = 0;       // SDL_Scancode / SDL mouse button / SDL_GamepadButton / SDL_GamepadAxis
    };

    inline Source key(SDL_Scancode c)           { return {SourceType::Key, int(c)}; }
    inline Source mouse_button(int b)           { return {SourceType::MouseButton, b}; }
    inline Source pad_button(SDL_GamepadButton b) { return {SourceType::GamepadButton, int(b)}; }
    inline Source pad_axis(SDL_GamepadAxis a)   { return {SourceType::GamepadAxis, int(a)}; }

    struct ActionBinding { int action; Source src; };
    // Digital axis: value = down(pos) - down(neg). Analog axis: pos is a GamepadAxis, value = stick * scale.
    struct AxisBinding { int axis; Source pos, neg; float scale; };

    struct ActionState {
        bool down, pressed, released;   // pressed/released are true for one frame only
    };

    struct Input {
        ActionState actions[MAX_ACTIONS];
        float axes[MAX_AXES];
        float mouse_dx, mouse_dy;       // accumulated over the frame
        float mouse_x, mouse_y;         // window coordinates
        bool mouse_clicked;             // left button went down this frame
        Source newest;                  // key or mouse button that went down this frame, bound or not (to choose keys)
        char text[64];                  // UTF-8 typed this frame (only while text input is started)
        int backspaces;                 // backspace presses this frame, including key repeat
        bool quit;
        SDL_Gamepad* pad;
        std::vector<ActionBinding> action_bindings;
        std::vector<AxisBinding> axis_bindings;
    };

    void input_create(Input* in);
    void input_destroy(Input* in);

    // Rebinding: clear first, then bind again.
    void input_bind_action(Input* in, int action, Source src);
    void input_clear_action(Input* in, int action);
    void input_bind_axis_digital(Input* in, int axis, Source pos, Source neg);
    void input_bind_axis_analog(Input* in, int axis, SDL_GamepadAxis stick, float scale = 1.0f);
    void input_clear_axis(Input* in, int axis);

    // Per frame: begin_frame, handle_event for each SDL event, then update.
    void input_begin_frame(Input* in);
    void input_handle_event(Input* in, const SDL_Event& e);
    void input_update(Input* in);

    inline bool action_down(const Input* in, int a)     { return in->actions[a].down; }
    inline bool action_pressed(const Input* in, int a)  { return in->actions[a].pressed; }
    inline bool action_released(const Input* in, int a) { return in->actions[a].released; }
    inline float axis_value(const Input* in, int a)     { return in->axes[a]; }
}
