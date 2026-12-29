#include <spaghetti/input.hpp>
#include <algorithm>
#include <cmath>

namespace spaghetti::input {
    namespace {
        constexpr float DEADZONE = 0.15f;
        constexpr float TRIGGER_DOWN = 0.5f;

        float pad_axis_value(const Input* in, int axis) {
            if (!in->pad) return 0.0f;
            const float v = SDL_GetGamepadAxis(in->pad, SDL_GamepadAxis(axis)) / 32767.0f;
            const float a = std::fabs(v);
            if (a < DEADZONE) return 0.0f;
            return std::copysign(std::min((a - DEADZONE) / (1.0f - DEADZONE), 1.0f), v);
        }

        bool source_down(const Input* in, Source s) {
            switch (s.type) {
                case SourceType::Key:
                    return SDL_GetKeyboardState(nullptr)[s.code];
                case SourceType::MouseButton:
                    return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_MASK(s.code)) != 0;
                case SourceType::GamepadButton:
                    return in->pad && SDL_GetGamepadButton(in->pad, SDL_GamepadButton(s.code));
                case SourceType::GamepadAxis:
                    return pad_axis_value(in, s.code) > TRIGGER_DOWN;
                default:
                    return false;
            }
        }

        // Event-driven edges, so a click shorter than a frame is not lost.
        void latch(Input* in, SourceType type, int code, bool pressed) {
            for (const ActionBinding& b : in->action_bindings) {
                if (b.src.type != type || b.src.code != code) continue;
                if (pressed) in->actions[b.action].pressed = true;
                else         in->actions[b.action].released = true;
            }
        }

        void open_first_gamepad(Input* in) {
            if (in->pad) return;
            int n = 0;
            SDL_JoystickID* ids = SDL_GetGamepads(&n);
            if (ids) {
                if (n > 0) in->pad = SDL_OpenGamepad(ids[0]);
                SDL_free(ids);
            }
        }
    }

    void input_create(Input* in) {
        *in = {};
        if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) SDL_Log("Gamepad init failed: %s", SDL_GetError());
        open_first_gamepad(in);
    }

    void input_destroy(Input* in) {
        if (in->pad) SDL_CloseGamepad(in->pad);
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        *in = {};
    }

    void input_bind_action(Input* in, int action, Source src) {
        in->action_bindings.push_back({action, src});
    }

    void input_clear_action(Input* in, int action) {
        std::erase_if(in->action_bindings, [action](const ActionBinding& b) { return b.action == action; });
    }

    void input_bind_axis_digital(Input* in, int axis, Source pos, Source neg) {
        in->axis_bindings.push_back({axis, pos, neg, 1.0f});
    }

    void input_bind_axis_analog(Input* in, int axis, SDL_GamepadAxis stick, float scale) {
        in->axis_bindings.push_back({axis, pad_axis(stick), {}, scale});
    }

    void input_clear_axis(Input* in, int axis) {
        std::erase_if(in->axis_bindings, [axis](const AxisBinding& b) { return b.axis == axis; });
    }

    void input_begin_frame(Input* in) {
        for (ActionState& a : in->actions) a.pressed = a.released = false;
        in->mouse_dx = in->mouse_dy = 0.0f;
        in->mouse_clicked = false;
        in->newest = {};
        in->text[0] = '\0';
        in->backspaces = 0;
    }

    void input_handle_event(Input* in, const SDL_Event& e) {
        switch (e.type) {
            case SDL_EVENT_QUIT:
                in->quit = true; break;
            case SDL_EVENT_TEXT_INPUT:
                SDL_strlcat(in->text, e.text.text, sizeof(in->text));
                break;
            case SDL_EVENT_MOUSE_MOTION:
                in->mouse_x = e.motion.x;
                in->mouse_y = e.motion.y;
                in->mouse_dx += e.motion.xrel;
                in->mouse_dy += e.motion.yrel;
                break;
            case SDL_EVENT_KEY_DOWN:
                if (e.key.scancode == SDL_SCANCODE_BACKSPACE) in->backspaces++;
                if (!e.key.repeat) {
                    in->newest = key(e.key.scancode);
                    latch(in, SourceType::Key, int(e.key.scancode), true);
                }
                break;
            case SDL_EVENT_KEY_UP:
                latch(in, SourceType::Key, int(e.key.scancode), false); break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (e.button.button == SDL_BUTTON_LEFT) in->mouse_clicked = true;
                in->newest = mouse_button(e.button.button);
                latch(in, SourceType::MouseButton, e.button.button, true); break;
            case SDL_EVENT_MOUSE_BUTTON_UP:
                latch(in, SourceType::MouseButton, e.button.button, false); break;
            case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
                latch(in, SourceType::GamepadButton, e.gbutton.button, true); break;
            case SDL_EVENT_GAMEPAD_BUTTON_UP:
                latch(in, SourceType::GamepadButton, e.gbutton.button, false); break;
            case SDL_EVENT_GAMEPAD_ADDED:
                open_first_gamepad(in); break;
            case SDL_EVENT_GAMEPAD_REMOVED:
                if (in->pad && SDL_GetGamepadID(in->pad) == e.gdevice.which) {
                    SDL_CloseGamepad(in->pad);
                    in->pad = nullptr;
                    open_first_gamepad(in);
                }
                break;
            default: break;
        }
    }

    void input_update(Input* in) {
        bool down[MAX_ACTIONS] = {};
        for (const ActionBinding& b : in->action_bindings)
            if (source_down(in, b.src)) down[b.action] = true;

        for (int i = 0; i < MAX_ACTIONS; i++) {
            ActionState& a = in->actions[i];
            if (down[i] && !a.down) a.pressed = true;
            if (!down[i] && a.down) a.released = true;
            a.down = down[i];
        }

        float axes[MAX_AXES] = {};
        for (const AxisBinding& b : in->axis_bindings) {
            if (b.pos.type == SourceType::GamepadAxis)
                axes[b.axis] += pad_axis_value(in, b.pos.code) * b.scale;
            else
                axes[b.axis] += float(source_down(in, b.pos)) - float(source_down(in, b.neg));
        }
        for (int i = 0; i < MAX_AXES; i++) in->axes[i] = std::clamp(axes[i], -1.0f, 1.0f);
    }
}
