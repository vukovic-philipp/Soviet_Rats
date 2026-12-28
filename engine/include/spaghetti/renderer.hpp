#pragma once

#include <cstdint>

#define SDL_MAIN_HANDLED
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

// Public renderer API. GPU objects, pipelines and mesh/texture storage are private to the engine.
namespace spaghetti::mesh { struct Mesh; }
namespace spaghetti::texture { struct Texture; }

namespace spaghetti::renderer {
    struct Material {
        glm::vec4 base_color{1.0f};   // multiplies the texture
        float roughness = 0.6f;       // 0 = tight highlight, 1 = broad
        float specular = 0.3f;        // highlight strength
    };

    // Mesh + texture + material. Owned by the asset store (assets.hpp); renderables only point at it.
    struct RegisteredModel {
        mesh::Mesh* mesh = nullptr;         // opaque: the geometry lives inside the engine
        texture::Texture* tex = nullptr;
        Material material{};
    };

    // position/rotation are the latest simulated transform; prev_* is the one from the step before.
    // The renderer blends the two with the frame's interpolation alpha.
        struct Renderable {
        RegisteredModel* model = nullptr;
        glm::vec3 position{0.0f};
        glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};
        float scale = 1.0f;
        glm::vec3 stretch{1.0f};          // per-axis factor on top of scale
        glm::vec4 tint{1.0f};             // multiplies the colour; alpha < 1 draws translucent, without shadow
        bool visible = true;
        bool outline = true;
        glm::vec3 prev_position{0.0f};
        glm::quat prev_rotation{1.0f, 0.0f, 0.0f, 0.0f};
    };

    // Teleport: no interpolation across this change.
    inline void renderable_snap(Renderable* r, glm::vec3 pos, glm::quat rot) {
        r->position = r->prev_position = pos;
        r->rotation = r->prev_rotation = rot;
    }

    // Per simulation step: remember the old transform, store the new one.
    inline void renderable_push(Renderable* r, glm::vec3 pos, glm::quat rot) {
        r->prev_position = r->position;
        r->prev_rotation = r->rotation;
        r->position = pos;
        r->rotation = rot;
    }

    constexpr int MAX_LIGHTS = 8;
    struct Light {
        enum Type : uint8_t { Directional, Point };
        Type type = Directional;
        glm::vec3 vec{0.0f, 1.0f, 0.0f};   // Directional: direction FROM the surface TOWARD the light. Point: position.
        glm::vec3 color{1.0f};
        float intensity = 1.0f;
        float range = 10.0f;               // Point only
    };

    constexpr float TEXT_BASE_PX = 32.0f;   // glyph height (pixels) at scale 1.0

    struct RenderStats {
        uint32_t draw_calls;   // shadow + main pass
        uint32_t drawn;        // renderables drawn in the main pass
        uint32_t culled;       // renderables skipped by frustum culling
    };

    // Tweak freely at any time.
    struct RenderSettings {
        float fov_deg = 60.0f;
        float near_plane = 0.3f;
        float far_plane = 500.0f;
        glm::vec3 ambient{0.45f, 0.45f, 0.52f};
        glm::vec3 sky{0.62f, 0.78f, 0.9f};
        float fog_distance = 0.0f;     // things fade towards the sky colour up to here; 0 = off
        float outline_distance = 1e9f; // no outlines on things further away than this
        bool shadows_enabled = true;   // light 0 casts shadows when it is directional
        float shadow_extent = 40.0f;   // half size (m) of the area around the camera covered by the shadow map
    };

    struct Renderer {
        RenderSettings settings;
        RenderStats stats;             // of the last frame
        struct Impl;                   // private: GPU device, pipelines, buffers, scratch
        Impl* impl = nullptr;
    };

    // hidden: no visible window (screenshots and automated runs).
    bool renderer_create(Renderer* r, const char* name, bool hidden = false);   // on failure everything is released
    void renderer_destroy(Renderer* r);                    // destroy the asset store first
    SDL_Window* renderer_window(const Renderer* r);
    void renderer_add_renderable(Renderer* r, Renderable* renderable);
    void renderer_remove_renderable(Renderer* r, Renderable* renderable);
    void renderer_set_camera(Renderer* r, glm::vec3 pos, float yaw, float pitch);
    int  renderer_add_light(Renderer* r, const Light& l);  // returns the light index, -1 if full
    void renderer_clear_lights(Renderer* r);
    void renderer_keep_lights(Renderer* r, int count);     // forgets all but the first ones

    // Loads a .ttf and registers it as `name` (Latin and Cyrillic glyphs, rasterised once at `bake_px` pixels; use a
    // value >= TEXT_BASE_PX * the largest scale you plan to draw at). Fonts live until renderer_destroy.
    // The first font loaded is the UI font. Returns false and logs on failure.
    bool renderer_load_font(Renderer* r, const char* path, const char* name, float bake_px = 64.0f);

    // --- Immediate-mode 2D overlay: submit every frame, drawn in call order on top of the scene ---
    // Coordinates are window pixels, origin top-left.
    void renderer_ui_rect(Renderer* r, float x, float y, float w, float h, glm::vec4 rgba);
    // UTF-8, '\n' starts a new line. (x, y) is the top-left corner.
    void renderer_ui_text(Renderer* r, float x, float y, float scale, glm::vec4 rgba, const char* text);
    float renderer_ui_text_width(const Renderer* r, float scale, const char* text);   // widest line
    void renderer_ui_size(const Renderer* r, float* w, float* h);
    // World position to window pixels, using the camera of the next frame. False if behind the camera.
    bool renderer_project(const Renderer* r, glm::vec3 world, float* x, float* y);

    // The next frame is also written to `path` as a BMP.
    void renderer_request_screenshot(Renderer* r, const char* path);

    // alpha in [0,1]: how far the frame is between the previous and the latest simulation step.
    void renderer_frame_tick(Renderer* r, float alpha = 1.0f);
}
