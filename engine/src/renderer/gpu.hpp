#pragma once
#include <SDL3/SDL.h>

namespace spaghetti::gpu {
    struct GPU {
        SDL_Window* window;
        SDL_GPUDevice* device;
        bool claimed;
    };

    struct DepthTarget {
        SDL_GPUTexture *tex;
        uint32_t w, h;
        SDL_GPUSampleCount samples;
    };

    // Multisampled picture that is resolved into the real target at the end of the main pass.
    struct ColorTarget {
        SDL_GPUTexture *tex;
        uint32_t w, h;
        SDL_GPUSampleCount samples;
    };

    struct Frame {
        SDL_GPUCommandBuffer *cmd;
        SDL_GPUTexture       *color;
        Uint32                w, h;
    };

    bool gpu_init(GPU* g, const char* title, int w, int h, bool hidden = false);

    void gpu_shutdown(GPU* g);

    // sampled = the depth texture can also be read by shaders (shadow maps).
    bool depth_ensure(DepthTarget *d, GPU* g, uint32_t w, uint32_t h, bool sampled = false,
                      SDL_GPUSampleCount samples = SDL_GPU_SAMPLECOUNT_1);

    void depth_destroy(DepthTarget *d, GPU* g);

    bool color_ensure(ColorTarget* c, GPU* g, uint32_t w, uint32_t h, SDL_GPUSampleCount samples, bool sampled = false);   // sampled: shaders can read it
    void color_destroy(ColorTarget* c, GPU* g);

    // The largest of 1, 2, 4, 8 that is no more than `wanted` and that the device can draw the window's format with.
    int supported_samples(const GPU* g, int wanted);

    Frame frame_begin(const GPU* g);

    void frame_end(Frame* f);

    // Depth-only pass that keeps its result (shadow map).
    SDL_GPURenderPass *begin_depth_pass(SDL_GPUCommandBuffer* cmd, const DepthTarget* d);

    // A GPU buffer that is refilled from the CPU every frame and grows on demand.
    struct DynamicBuffer {
        SDL_GPUBuffer* buf;
        SDL_GPUTransferBuffer* transfer;
        uint32_t capacity;
    };
    bool dynbuf_reserve(DynamicBuffer* b, GPU* g, SDL_GPUBufferUsageFlags usage, uint32_t bytes);
    void* dynbuf_map(DynamicBuffer* b, GPU* g);                       // after reserve
    void dynbuf_upload(DynamicBuffer* b, GPU* g, SDL_GPUCommandBuffer* cmd, uint32_t bytes);  // unmaps + copies
    void dynbuf_destroy(DynamicBuffer* b, GPU* g);

    // msaa: draw into this and resolve into the frame; nullptr draws into the frame itself.
    SDL_GPURenderPass *begin_main_pass(const Frame* f, const ColorTarget* msaa, const DepthTarget* d, SDL_FColor clear);

    // Draws on top of what is in the frame, one sample per pixel, no depth.
    SDL_GPURenderPass *begin_overlay_pass(const Frame* f);

    SDL_GPUShader* load_shader(gpu::GPU* g, const char* name, SDL_GPUShaderStage stage, uint32_t num_uniform_buffers = 0, uint32_t num_samplers = 0, uint32_t num_storage_buffers = 0);

}