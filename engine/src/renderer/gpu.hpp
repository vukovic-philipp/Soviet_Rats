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
    };

    struct Frame {
        SDL_GPUCommandBuffer *cmd;
        SDL_GPUTexture       *color;
        Uint32                w, h;
    };

    bool gpu_init(GPU* g, const char* title, int w, int h, bool hidden = false);

    void gpu_shutdown(GPU* g);

    // sampled = the depth texture can also be read by shaders (shadow maps).
    bool depth_ensure(DepthTarget *d, GPU* g, uint32_t w, uint32_t h, bool sampled = false);

    void depth_destroy(DepthTarget *d, GPU* g);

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

    SDL_GPURenderPass *begin_main_pass(const Frame* f, const DepthTarget* d, SDL_FColor clear);

    SDL_GPUShader* load_shader(gpu::GPU* g, const char* name, SDL_GPUShaderStage stage, uint32_t num_uniform_buffers = 0, uint32_t num_samplers = 0);

}