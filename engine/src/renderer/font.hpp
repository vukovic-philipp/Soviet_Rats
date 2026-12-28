#pragma once
#include <vector>
#include <SDL3/SDL.h>
#include "gpu.hpp"

namespace spaghetti::font {
    // Latin with its extensions, Romanian comma letters, Cyrillic, dashes and quotes, the numero sign.
    struct Range { int first, count; };
    constexpr Range RANGES[] = {{32, 352}, {0x218, 4}, {0x400, 96}, {0x2010, 32}, {0x2116, 1}};
    constexpr int CHAR_COUNT = 352 + 4 + 96 + 32 + 1;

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

    const Glyph& font_glyph(const Font* f, uint32_t codepoint);   // '?' if there is none
    bool font_load(Font* f, gpu::GPU* g, const char* path, float bake_px);
    void font_destroy(Font* f, gpu::GPU* g);
}
