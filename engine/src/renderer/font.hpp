#pragma once
#include <vector>
#include <SDL3/SDL.h>
#include "gpu.hpp"

namespace spaghetti::font {
    constexpr int FIRST_CHAR = 32;
    constexpr int CHAR_COUNT = 224;   // 32..255 (Latin-1)

    struct Glyph { float x0, y0, x1, y1; float xoff, yoff, xadvance; };   // atlas pixels / baked-size pixels

    struct Font {
        SDL_GPUTexture* atlas = nullptr;
        SDL_GPUSampler* sampler = nullptr;
        uint32_t atlas_w = 0, atlas_h = 0;
        float bake_px = 0;     // pixel height the glyphs were rasterised at
        float ascent = 0;      // all in baked pixels
        float line_height = 0;
        Glyph glyphs[CHAR_COUNT]{};
    };

    bool font_load(Font* f, gpu::GPU* g, const char* path, float bake_px);
    void font_destroy(Font* f, gpu::GPU* g);
}
