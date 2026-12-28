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
    constexpr uint32_t SHADOW_MAP_SIZE = 2048;

    struct DrawRange { RegisteredModel* model; uint32_t first, count; };

    struct TextVertex {
        glm::vec2 pos;     // window pixels, origin top-left
        glm::vec2 uv;
        glm::vec4 color;
    };

    struct TextRange { font::Font* font; uint32_t first, count; };

    struct Renderer::Impl {
        gpu::GPU gpu{};
        SDL_GPUGraphicsPipeline* pipeline = nullptr;
        SDL_GPUGraphicsPipeline* shadow_pipeline = nullptr;
        SDL_GPUGraphicsPipeline* outline_pipeline = nullptr;
        SDL_GPUGraphicsPipeline* ghost_pipeline = nullptr;
        std::string screenshot_path;
        gpu::DepthTarget depth{};
        gpu::DepthTarget shadow_map{};
        SDL_GPUSampler* shadow_sampler = nullptr;
        gpu::DynamicBuffer instances{};
        std::vector<Renderable*> renderables;

        glm::vec3 cam_pos{0.0f};
        float cam_yaw = 0.0f;
        float cam_pitch = 0.0f;

        Light lights[MAX_LIGHTS];
        int light_count = 0;

        // 2D overlay
        std::unordered_map<std::string, std::unique_ptr<font::Font>> fonts;
        font::Font* ui_font = nullptr;
        SDL_GPUGraphicsPipeline* text_pipeline = nullptr;
        gpu::DynamicBuffer text_buffer{};
        std::vector<TextVertex> text_vertices;   // filled by renderer_ui_*, drawn and cleared each frame
        std::vector<TextRange> text_ranges;

        // per-frame scratch, kept to avoid reallocating
        std::vector<Renderable*> sorted;
        std::vector<pipelines::InstanceData> inst_all, inst_visible;
        std::vector<DrawRange> ranges_all, ranges_visible, ranges_outline, ranges_ghost;
        std::vector<pipelines::InstanceData> inst_ghost;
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
