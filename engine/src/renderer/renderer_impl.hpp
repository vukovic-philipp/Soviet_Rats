#pragma once
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include <spaghetti/renderer.hpp>

#include "font.hpp"
#include "gpu.hpp"
#include "mesh.hpp"
#include "pipelines.hpp"
#include "texture.hpp"

namespace spaghetti::renderer {
    struct DrawRange { RegisteredModel* model; uint32_t first, count; bool posed; };   // posed: bent by a skeleton

    struct TextVertex {
        glm::vec2 pos;     // window pixels, origin top-left
        glm::vec2 uv;
        glm::vec4 color;
        glm::vec4 shape;   // x = 0: glyph; x = -1: solid; x = -2: picture; else a rounded box: half width, half height, radius, softness
    };

    // One typeface rasterised at several sizes, smallest first, so that small text stays sharp.
    struct FontFamily { std::vector<std::unique_ptr<font::Font>> sizes; };

    struct TextRange { const font::Font* font; uint32_t first, count; bool picture = false; };   // picture: the inset instead of letters

    struct Renderer::Impl {
        gpu::GPU gpu{};
        // drawn in the main pass: made again when the number of samples changes
        int samples = 0;
        int samples_asked = 0;                   // for which the device was last asked
        // [0] for stiff models, [1] for posed ones
        SDL_GPUGraphicsPipeline* pipeline[2] = {};
        SDL_GPUGraphicsPipeline* shadow_pipeline[2] = {};
        SDL_GPUGraphicsPipeline* outline_pipeline[2] = {};
        SDL_GPUGraphicsPipeline* ghost_pipeline[2] = {};
        std::string screenshot_path;
        gpu::ColorTarget msaa{};
        gpu::ColorTarget sharp{};                // the scene before it is blurred
        SDL_GPUGraphicsPipeline* blur_pipeline = nullptr;
        SDL_GPUSampler* blur_sampler = nullptr;
        bool vsync = true;
        gpu::DepthTarget depth{};
        gpu::DepthTarget shadow_map{};
        SDL_GPUSampler* shadow_sampler = nullptr;
        gpu::DynamicBuffer instances{};
        gpu::DynamicBuffer joints{};             // matrices of all posed models of the frame
        std::vector<Renderable*> renderables;

        glm::vec3 cam_pos{0.0f};
        float cam_yaw = 0.0f;
        float cam_pitch = 0.0f;

        Light lights[MAX_LIGHTS];
        int light_count = 0;

        // 2D overlay
        std::unordered_map<std::string, FontFamily> fonts;
        const FontFamily* ui_font = nullptr;     // the first one loaded
        glm::vec2 ui_pivot{0.0f};
        float ui_angle = 0.0f;
        SDL_GPUGraphicsPipeline* text_pipeline = nullptr;
        gpu::DynamicBuffer text_buffer{};
        std::vector<TextVertex> text_vertices;   // filled by renderer_ui_*, drawn and cleared each frame
        std::vector<TextRange> text_ranges;

        // the inset picture
        bool inset_on = false;                   // asked for this frame
        Inset inset{};
        glm::vec2 inset_size{0.0f};
        gpu::ColorTarget inset_msaa{}, inset_picture{};
        gpu::DepthTarget inset_depth{};

        // per-frame scratch, kept to avoid reallocating
        std::vector<Renderable*> sorted;
        std::vector<pipelines::InstanceData> inst_all, inst_visible;
        std::vector<DrawRange> ranges_all, ranges_visible, ranges_outline, ranges_ghost;
        std::vector<pipelines::InstanceData> inst_ghost, inst_inset;
        std::vector<DrawRange> ranges_inset, ranges_inset_outline;
        std::vector<glm::mat4> joint_matrices;
    };

    // text.cpp
    SDL_GPUGraphicsPipeline* text_pipeline_create(gpu::GPU* g);
    void text_destroy_all(Renderer::Impl* impl);

    struct LightGPU {
        glm::vec4 pos_type;
        glm::vec4 color_range;
    };

    struct FrameUBO {
        glm::mat4 light_vp;
        glm::vec4 ambient;
        glm::vec4 cam_pos;
        glm::vec4 params;
        glm::vec4 fog;
        LightGPU lights[MAX_LIGHTS];
    };

    struct MaterialUBO {
        glm::vec4 base_color;
        glm::vec4 params;
    };
}
