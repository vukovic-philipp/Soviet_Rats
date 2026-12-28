#include <spaghetti/engine.hpp>

namespace spaghetti::engine {

    bool engine_create(Engine* e, const char* title, bool hidden) {
        if (!renderer::renderer_create(&e->renderer, title, hidden)) return false;   // releases its own resources on failure
        if (!physics::world_create(&e->physics, physics::WorldConfig{})) {
            SDL_Log("engine_create: physics world failed");
            renderer::renderer_destroy(&e->renderer);
            return false;
        }
        input::input_create(&e->input);
        return true;
    }

    void engine_quit(Engine* e) { e->running = false; }

    int engine_run(Engine* e, const GameHooks* g) {
        if (g->init) g->init(e, g->user);

        e->running = true;
        e->accumulator = 0.0f;
        e->last_ns = SDL_GetTicksNS();
        int fps_frames = 0;
        float fps_timer = 0.0f;

        while (e->running) {
            input::input_begin_frame(&e->input);
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) input::input_handle_event(&e->input, ev);
            input::input_update(&e->input);
            if (e->input.quit) break;

            const uint64_t now = SDL_GetTicksNS();
            const float frame_dt = (now - e->last_ns) * 1e-9f;
            e->last_ns = now;

            e->accumulator += frame_dt;
            if (e->accumulator > 0.25f) e->accumulator = 0.25f;   // avoids the spiral of death after a stall
            while (e->accumulator >= physics::DPTS) {
                if (g->fixed_update) g->fixed_update(e, g->user, physics::DPTS);
                physics::world_step(&e->physics, physics::DPTS);
                physics::body_links_sync(&e->links, &e->physics);
                if (g->after_step) g->after_step(e, g->user, physics::DPTS);
                e->accumulator -= physics::DPTS;
            }

            const float alpha = e->accumulator / physics::DPTS;
            if (g->frame_update) g->frame_update(e, g->user, frame_dt, alpha);
            renderer::renderer_frame_tick(&e->renderer, alpha);

            fps_frames++;
            fps_timer += frame_dt;
            if (fps_timer >= 1.0f) {
                e->stats.fps = float(fps_frames) / fps_timer;
                fps_frames = 0;
                fps_timer = 0.0f;
            }
        }

        if (g->shutdown) g->shutdown(e, g->user);
        return 0;
    }

    void engine_destroy(Engine* e) {
        input::input_destroy(&e->input);
        physics::world_destroy(&e->physics);
        renderer::assets_destroy(&e->assets, &e->renderer);
        renderer::renderer_destroy(&e->renderer);
    }
}
