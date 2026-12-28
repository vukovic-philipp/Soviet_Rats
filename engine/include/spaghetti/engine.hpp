#pragma once
#include <cstdint>

#include <spaghetti/input.hpp>
#include <spaghetti/body_link.hpp>
#include <spaghetti/physics.hpp>
#include <spaghetti/assets.hpp>
#include <spaghetti/renderer.hpp>

// Owns the subsystems (renderer, physics, input) and runs the main loop with a fixed physics step.
// Game code plugs in through GameHooks and never writes the loop itself.
namespace spaghetti::engine {

    // Shown in the window title once a second. Games can fill in their own counters.
    struct DebugStats {
        float fps;
        uint32_t entities;      // set by the game
    };

    struct Engine {
        renderer::Renderer renderer;
        renderer::Assets assets;      // shared meshes / textures / models, looked up by name
        physics::World physics;
        physics::BodyLinks links;     // physics body -> renderable sync, done after every step
        input::Input input;
        DebugStats stats;
        bool running;
        float accumulator;
        uint64_t last_ns;
    };

    struct GameHooks {
        void* user;
        void (*init)(Engine*, void* user);
        // Fixed step (physics::DPTS). Engine steps physics and syncs body links right after.
        void (*fixed_update)(Engine*, void* user, float dt);
        // Once per rendered frame, before drawing. alpha = fraction of the next fixed step already elapsed.
        void (*frame_update)(Engine*, void* user, float dt, float alpha);
        // After each physics step and body-link sync (contact events are ready).
        void (*after_step)(Engine*, void* user, float dt);
        void (*shutdown)(Engine*, void* user);   // before physics / input are torn down
    };

    bool engine_create(Engine* e, const char* title, bool hidden = false);
    int  engine_run(Engine* e, const GameHooks* hooks);
    void engine_quit(Engine* e);
    void engine_destroy(Engine* e);
}
