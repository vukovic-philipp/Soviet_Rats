#include "font.hpp"

#include <cstring>
#include <iterator>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

namespace spaghetti::font {
    bool font_load(Font* f, gpu::GPU* g, const char* path, float bake_px) {
        *f = {};
        if (bake_px < 8.0f) bake_px = 8.0f;

        size_t size = 0;
        void* file = SDL_LoadFile(path, &size);
        if (!file) { SDL_Log("Could not load font %s: %s", path, SDL_GetError()); return false; }
        const auto* ttf = static_cast<const unsigned char*>(file);

        stbtt_fontinfo info;
        if (!stbtt_InitFont(&info, ttf, stbtt_GetFontOffsetForIndex(ttf, 0))) {
            SDL_Log("%s is not a usable TrueType font", path);
            SDL_free(file);
            return false;
        }

        // Grow the atlas until every glyph fits.
        std::vector<unsigned char> pixels;
        std::vector<stbtt_packedchar> baked(CHAR_COUNT);
        stbtt_pack_range ranges[std::size(RANGES)]{};
        for (size_t i = 0, at = 0; i < std::size(RANGES); at += size_t(RANGES[i++].count)) {
            ranges[i].font_size = bake_px;
            ranges[i].first_unicode_codepoint_in_range = RANGES[i].first;
            ranges[i].num_chars = RANGES[i].count;
            ranges[i].chardata_for_range = baked.data() + at;
        }
        uint32_t dim = 512;
        for (;; dim *= 2) {
            pixels.assign(size_t(dim) * dim, 0);
            stbtt_pack_context pack;
            if (!stbtt_PackBegin(&pack, pixels.data(), int(dim), int(dim) - 4, int(dim), 1, nullptr)) { SDL_free(file); return false; }
            const bool fits = stbtt_PackFontRanges(&pack, ttf, 0, ranges, int(std::size(RANGES)));
            stbtt_PackEnd(&pack);
            if (fits) break;                               // the bottom rows hold the white patch
            if (dim >= 4096) { SDL_Log("Font %s does not fit a 4096 atlas at %.0f px", path, bake_px); SDL_free(file); return false; }
        }

        // A white 3x3 patch in the corner: solid UI rectangles sample it.
        for (uint32_t y = dim - 3; y < dim; y++)
            for (uint32_t x = dim - 3; x < dim; x++) pixels[size_t(y) * dim + x] = 255;

        int asc, desc, gap;
        stbtt_GetFontVMetrics(&info, &asc, &desc, &gap);
        const float s = stbtt_ScaleForPixelHeight(&info, bake_px);
        f->ascent = float(asc) * s;
        f->line_height = float(asc - desc + gap) * s;
        f->bake_px = bake_px;
        f->atlas_w = f->atlas_h = dim;
        SDL_free(file);

        for (int i = 0; i < CHAR_COUNT; i++) {
            const stbtt_packedchar& b = baked[size_t(i)];
            f->glyphs[i] = { float(b.x0), float(b.y0), float(b.x1), float(b.y1), b.xoff, b.yoff, b.xadvance };
        }

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
        ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width = dim; ti.height = dim;
        ti.layer_count_or_depth = 1; ti.num_levels = 1;
        ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
        f->atlas = SDL_CreateGPUTexture(g->device, &ti);

        SDL_GPUTransferBufferCreateInfo tbi{};
        tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbi.size = uint32_t(pixels.size());
        SDL_GPUTransferBuffer* transfer = SDL_CreateGPUTransferBuffer(g->device, &tbi);

        SDL_GPUSamplerCreateInfo si{};
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        f->sampler = SDL_CreateGPUSampler(g->device, &si);

        void* mapped = transfer ? SDL_MapGPUTransferBuffer(g->device, transfer, false) : nullptr;
        if (!f->atlas || !f->sampler || !mapped) {
            SDL_Log("Font atlas create failed: %s", SDL_GetError());
            if (transfer) SDL_ReleaseGPUTransferBuffer(g->device, transfer);
            font_destroy(f, g);
            return false;
        }
        std::memcpy(mapped, pixels.data(), pixels.size());
        SDL_UnmapGPUTransferBuffer(g->device, transfer);

        SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(g->device);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = transfer;
        src.pixels_per_row = dim; src.rows_per_layer = dim;
        SDL_GPUTextureRegion dst{};
        dst.texture = f->atlas; dst.w = dim; dst.h = dim; dst.d = 1;
        SDL_UploadToGPUTexture(copy, &src, &dst, false);
        SDL_EndGPUCopyPass(copy);
        SDL_SubmitGPUCommandBuffer(cmd);
        SDL_ReleaseGPUTransferBuffer(g->device, transfer);
        return true;
    }

    const Glyph& font_glyph(const Font* f, uint32_t cp) {
        if (cp == 0x21A || cp == 0x21B) cp -= 0x21A - 0x162;     // T with comma: Roboto only has it under its cedilla number
        int at = 0;
        for (const Range& r : RANGES) {
            if (cp >= uint32_t(r.first) && cp < uint32_t(r.first + r.count)) return f->glyphs[at + int(cp) - r.first];
            at += r.count;
        }
        return f->glyphs['?' - RANGES[0].first];
    }

    void font_destroy(Font* f, gpu::GPU* g) {
        if (f->sampler) SDL_ReleaseGPUSampler(g->device, f->sampler);
        if (f->atlas) SDL_ReleaseGPUTexture(g->device, f->atlas);
        *f = {};
    }
}
