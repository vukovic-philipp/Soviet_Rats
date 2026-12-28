#include "renderer_impl.hpp"
#include <algorithm>

namespace spaghetti::renderer {
    SDL_GPUGraphicsPipeline* text_pipeline_create(gpu::GPU* g) {
        SDL_GPUShader* vs = gpu::load_shader(g, "text.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 1);
        SDL_GPUShader* fs = gpu::load_shader(g, "text.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
        if (!vs || !fs) {
            if (vs) SDL_ReleaseGPUShader(g->device, vs);
            if (fs) SDL_ReleaseGPUShader(g->device, fs);
            return nullptr;
        }

        SDL_GPUVertexBufferDescription vb{};
        vb.slot = 0; vb.pitch = sizeof(TextVertex); vb.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
        SDL_GPUVertexAttribute attrs[3]{};
        attrs[0] = { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(TextVertex, pos) };
        attrs[1] = { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(TextVertex, uv) };
        attrs[2] = { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(TextVertex, color) };

        SDL_GPUColorTargetDescription color_desc{};
        color_desc.format = SDL_GetGPUSwapchainTextureFormat(g->device, g->window);
        color_desc.blend_state.enable_blend = true;
        color_desc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        color_desc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        color_desc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        color_desc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        color_desc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        color_desc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;

        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader = vs;
        pi.fragment_shader = fs;
        pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pi.vertex_input_state.vertex_buffer_descriptions = &vb;
        pi.vertex_input_state.num_vertex_buffers = 1;
        pi.vertex_input_state.vertex_attributes = attrs;
        pi.vertex_input_state.num_vertex_attributes = 3;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        // Drawn inside the main pass (which has a depth target), but ignores depth entirely.
        pi.depth_stencil_state.enable_depth_test = false;
        pi.depth_stencil_state.enable_depth_write = false;
        pi.target_info.color_target_descriptions = &color_desc;
        pi.target_info.num_color_targets = 1;
        pi.target_info.has_depth_stencil_target = true;
        pi.target_info.depth_stencil_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

        SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(g->device, &pi);
        if (!pipeline) SDL_Log("Text pipeline failed: %s", SDL_GetError());
        SDL_ReleaseGPUShader(g->device, vs);
        SDL_ReleaseGPUShader(g->device, fs);
        return pipeline;
    }

    namespace {
        void quad(Renderer::Impl* impl, font::Font* f, float x0, float y0, float x1, float y1,
                  float u0, float v0, float u1, float v1, glm::vec4 color) {
            const TextVertex a{{x0, y0}, {u0, v0}, color}, b{{x1, y0}, {u1, v0}, color};
            const TextVertex c{{x1, y1}, {u1, v1}, color}, d{{x0, y1}, {u0, v1}, color};
            if (impl->text_ranges.empty() || impl->text_ranges.back().font != f)
                impl->text_ranges.push_back({f, uint32_t(impl->text_vertices.size()), 0});
            impl->text_vertices.insert(impl->text_vertices.end(), {a, b, c, a, c, d});
            impl->text_ranges.back().count += 6;
        }
    }

    void text_destroy_all(Renderer::Impl* impl) {
        for (auto& [name, font] : impl->fonts) font::font_destroy(font.get(), &impl->gpu);
        impl->fonts.clear();
        impl->ui_font = nullptr;
        gpu::dynbuf_destroy(&impl->text_buffer, &impl->gpu);
    }

    // --- public API ---

    bool renderer_load_font(Renderer* r, const char* path, const char* name, float bake_px) {
        if (r->impl->fonts.contains(name)) return true;
        auto f = std::make_unique<font::Font>();
        if (!font::font_load(f.get(), &r->impl->gpu, path, bake_px)) return false;
        if (!r->impl->ui_font) r->impl->ui_font = f.get();
        r->impl->fonts.emplace(name, std::move(f));
        return true;
    }

    void renderer_ui_rect(Renderer* r, float x, float y, float w, float h, glm::vec4 rgba) {
        font::Font* f = r->impl->ui_font;
        if (!f) return;
        const float u = (float(f->atlas_w) - 1.5f) / float(f->atlas_w);
        const float v = (float(f->atlas_h) - 1.5f) / float(f->atlas_h);
        quad(r->impl, f, x, y, x + w, y + h, u, v, u, v, rgba);
    }

    void renderer_ui_text(Renderer* r, float x, float y, float scale, glm::vec4 rgba, const char* text) {
        font::Font* f = r->impl->ui_font;
        if (!f || !text) return;
        const float k = scale * TEXT_BASE_PX / f->bake_px;   // baked pixels -> window pixels
        const float inv_w = 1.0f / float(f->atlas_w), inv_h = 1.0f / float(f->atlas_h);
        float cx = x;
        float baseline = y + f->ascent * k;
        const char* p = text;
        for (Uint32 cp; (cp = SDL_StepUTF8(&p, nullptr)) != 0;) {
            if (cp == '\n') { cx = x; baseline += f->line_height * k; continue; }
            if (cp < font::FIRST_CHAR) continue;
            if (cp >= font::FIRST_CHAR + font::CHAR_COUNT) cp = '?';
            const font::Glyph& g = f->glyphs[cp - font::FIRST_CHAR];
            if (g.x1 > g.x0 && g.y1 > g.y0) {
                const float x0 = cx + g.xoff * k, y0 = baseline + g.yoff * k;
                quad(r->impl, f, x0, y0, x0 + (g.x1 - g.x0) * k, y0 + (g.y1 - g.y0) * k,
                     g.x0 * inv_w, g.y0 * inv_h, g.x1 * inv_w, g.y1 * inv_h, rgba);
            }
            cx += g.xadvance * k;
        }
    }

    float renderer_ui_text_width(const Renderer* r, float scale, const char* text) {
        const font::Font* f = r->impl->ui_font;
        if (!f || !text) return 0.0f;
        const float k = scale * TEXT_BASE_PX / f->bake_px;
        float line = 0.0f, widest = 0.0f;
        const char* p = text;
        for (Uint32 cp; (cp = SDL_StepUTF8(&p, nullptr)) != 0;) {
            if (cp == '\n') { line = 0.0f; continue; }
            if (cp < font::FIRST_CHAR) continue;
            if (cp >= font::FIRST_CHAR + font::CHAR_COUNT) cp = '?';
            line += f->glyphs[cp - font::FIRST_CHAR].xadvance * k;
            widest = std::max(widest, line);
        }
        return widest;
    }
}
