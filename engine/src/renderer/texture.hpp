#pragma once
#include <SDL3/SDL.h>
#include "gpu.hpp"
namespace spaghetti::texture {
    struct Texture {
        SDL_GPUTexture* tex;
        SDL_GPUSampler* sampler;
        uint32_t w, h;
    };

    bool texture_load(Texture* t, gpu::GPU* g, const char* path);
    bool texture_load_memory(Texture* t, gpu::GPU* g, const uint8_t* data, uint32_t size);
    bool texture_create_solid(Texture* t, gpu::GPU* g, uint32_t rgba);   // 1x1, bytes R,G,B,A in memory order
    void texture_destroy(Texture* t, gpu::GPU* g);
    void texture_bind(SDL_GPURenderPass* pass, const Texture* t, uint32_t slot);

}