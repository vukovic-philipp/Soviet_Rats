#pragma once
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <glm/mat4x4.hpp>

#include "gpu.hpp"

namespace spaghetti::pipelines {
    struct Vertex {
        glm::vec3 pos;
        glm::vec3 normal;
        glm::vec3 color;
        glm::vec2 uv;
        glm::vec3 smooth;   // position-averaged normal, used to expand the outline hull
    };

    // Vertex slot 0 = mesh vertices, slot 1 = one of these per instance.
    struct InstanceData {
        glm::mat4 model;
        glm::vec4 tint;
        glm::uvec4 joints;   // x = first of its matrices in the joint buffer (skinned pipelines only)
    };

    // Vertex slot 2, skinned pipelines only.
    struct SkinVertex {
        uint8_t joints[4];
        uint8_t weights[4];  // sum is 255
    };

    // samples: per pixel, must match the targets of the pass they draw in.
    // skinned: reads joint matrices from vertex storage buffer 0.
    SDL_GPUGraphicsPipeline* create_scene_pipeline(gpu::GPU* g, SDL_GPUSampleCount samples, bool skinned);
    SDL_GPUGraphicsPipeline* create_blur_pipeline(gpu::GPU* g);      // covers the screen, no vertices, no depth
    SDL_GPUGraphicsPipeline* create_shadow_pipeline(gpu::GPU* g, bool skinned);
    SDL_GPUGraphicsPipeline* create_outline_pipeline(gpu::GPU* g, SDL_GPUSampleCount samples, bool skinned);
    SDL_GPUGraphicsPipeline* create_ghost_pipeline(gpu::GPU* g, SDL_GPUSampleCount samples, bool skinned);
}
