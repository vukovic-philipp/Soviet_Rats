#include "renderer_impl.hpp"
#include <algorithm>
#include <cmath>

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
        SDL_GPUVertexAttribute attrs[4]{};
        attrs[0] = { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(TextVertex, pos) };
        attrs[1] = { 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(TextVertex, uv) };
        attrs[2] = { 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(TextVertex, color) };
        attrs[3] = { 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(TextVertex, shape) };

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
        pi.vertex_input_state.num_vertex_attributes = 4;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        pi.target_info.color_target_descriptions = &color_desc;
        pi.target_info.num_color_targets = 1;

        SDL_GPUGraphicsPipeline* pipeline = SDL_CreateGPUGraphicsPipeline(g->device, &pi);
        if (!pipeline) SDL_Log("Text pipeline failed: %s", SDL_GetError());
        SDL_ReleaseGPUShader(g->device, vs);
        SDL_ReleaseGPUShader(g->device, fs);
        return pipeline;
    }

    namespace {
        const glm::vec4 GLYPH{0.0f}, SOLID{-1.0f, 0.0f, 0.0f, 0.0f}, PICTURE{-2.0f, 0.0f, 0.0f, 0.0f};

        void vertex(Renderer::Impl* impl, glm::vec2 pos, glm::vec2 uv, glm::vec4 color, glm::vec4 shape) {
            if (impl->ui_angle != 0.0f) {
                const glm::vec2 d = pos - impl->ui_pivot;
                const float c = std::cos(impl->ui_angle), s = std::sin(impl->ui_angle);
                pos = impl->ui_pivot + glm::vec2(c * d.x - s * d.y, s * d.x + c * d.y);
            }
            impl->text_vertices.push_back({pos, uv, color, shape});
            impl->text_ranges.back().count++;
        }

        // Shapes do not read the atlas, so they join whatever range is open.
        bool open_range(Renderer::Impl* impl, const font::Font* f = nullptr) {
            if (!impl->ui_font) return false;
            if (impl->text_ranges.empty() || impl->text_ranges.back().picture || (f && impl->text_ranges.back().font != f))
                impl->text_ranges.push_back({f ? f : impl->ui_font->sizes.front().get(), uint32_t(impl->text_vertices.size()), 0});
            return true;
        }

        void quad(Renderer::Impl* impl, glm::vec2 lo, glm::vec2 hi, glm::vec2 uv0, glm::vec2 uv1, const glm::vec4 (&c)[4], glm::vec4 shape) {
            const glm::vec2 at[4] = {lo, {hi.x, lo.y}, hi, {lo.x, hi.y}}, uv[4] = {uv0, {uv1.x, uv0.y}, uv1, {uv0.x, uv1.y}};
            for (int i : {0, 1, 2, 0, 2, 3}) vertex(impl, at[i], uv[i], c[i], shape);
        }

        const FontFamily* family(const Renderer* r, const char* name) {
            if (!name) return r->impl->ui_font;
            const auto it = r->impl->fonts.find(name);
            return it == r->impl->fonts.end() ? r->impl->ui_font : &it->second;
        }

        // The smallest size that need not be enlarged (much).
        const font::Font* size_for(const FontFamily* fam, float px) {
            for (const auto& f : fam->sizes) if (f->bake_px >= px * 0.95f) return f.get();
            return fam->sizes.back().get();
        }
    }

    void text_destroy_all(Renderer::Impl* impl) {
        for (auto& [name, fam] : impl->fonts)
            for (auto& f : fam.sizes) font::font_destroy(f.get(), &impl->gpu);
        impl->fonts.clear();
        impl->ui_font = nullptr;
        gpu::dynbuf_destroy(&impl->text_buffer, &impl->gpu);
    }

    // --- public API ---

    bool renderer_load_font(Renderer* r, const char* path, const char* name, float bake_px) {
        if (r->impl->fonts.contains(name)) return true;
        FontFamily fam;
        for (float share : {0.22f, 0.36f, 0.6f, 1.0f}) {
            auto f = std::make_unique<font::Font>();
            if (!font::font_load(f.get(), &r->impl->gpu, path, bake_px * share)) {
                for (auto& loaded : fam.sizes) font::font_destroy(loaded.get(), &r->impl->gpu);
                return false;
            }
            fam.sizes.push_back(std::move(f));
        }
        const auto it = r->impl->fonts.emplace(name, std::move(fam)).first;
        if (!r->impl->ui_font) r->impl->ui_font = &it->second;      // map nodes stay where they are
        return true;
    }

    void renderer_ui_rotate(Renderer* r, glm::vec2 pivot, float radians) {
        r->impl->ui_pivot = pivot;
        r->impl->ui_angle = radians;
    }

    void renderer_ui_rect(Renderer* r, float x, float y, float w, float h, glm::vec4 rgba) {
        renderer_ui_gradient(r, x, y, w, h, rgba, rgba, rgba, rgba);
    }

    void renderer_ui_gradient(Renderer* r, float x, float y, float w, float h,
                              glm::vec4 top_left, glm::vec4 top_right, glm::vec4 bottom_right, glm::vec4 bottom_left) {
        if (!open_range(r->impl)) return;
        quad(r->impl, {x, y}, {x + w, y + h}, {0, 0}, {0, 0}, {top_left, top_right, bottom_right, bottom_left}, SOLID);
    }

    void renderer_ui_box(Renderer* r, float x, float y, float w, float h, float radius, glm::vec4 rgba, float softness) {
        if (w <= 0.0f || h <= 0.0f || !open_range(r->impl)) return;
        const glm::vec2 half(w / 2, h / 2), mid(x + w / 2, y + h / 2), reach = half + std::max(softness, 1.0f);
        const glm::vec4 shape(half, std::clamp(radius, 0.0f, std::min(half.x, half.y)), std::max(softness, 0.0f));
        quad(r->impl, mid - reach, mid + reach, -reach, reach, {rgba, rgba, rgba, rgba}, shape);
    }

    void renderer_ui_inset(Renderer* r, float x, float y, float w, float h, const Inset& view) {
        Renderer::Impl* im = r->impl;
        if (w < 1.0f || h < 1.0f || !im->ui_font || im->inset_on) return;
        im->inset_on = true;
        im->inset = view;
        im->inset_size = {std::round(w), std::round(h)};
        im->text_ranges.push_back({im->ui_font->sizes.front().get(), uint32_t(im->text_vertices.size()), 0, true});
        const glm::vec4 white(1.0f);
        const glm::vec2 at(std::round(x), std::round(y));
        quad(im, at, at + im->inset_size, {0, 0}, {1, 1}, {white, white, white, white}, PICTURE);
    }

    void renderer_ui_polygon(Renderer* r, const glm::vec2* p, int count, glm::vec4 rgba) {
        if (count < 3 || !open_range(r->impl)) return;
        glm::vec2 mid(0.0f);
        float area = 0.0f;
        for (int i = 0; i < count; i++) {
            const glm::vec2 a = p[i], b = p[(i + 1) % count];
            mid += a / float(count);
            area += a.x * b.y - b.x * a.y;
        }
        // Which way is out at a corner, long enough to move both its edges by one pixel (sharp corners are cut off).
        const auto out = [&](int i) {
            const auto normal = [&](glm::vec2 a, glm::vec2 b) {
                const glm::vec2 d = b - a;
                const float len = glm::length(d);
                return len > 1e-4f ? glm::vec2(d.y, -d.x) / (area > 0.0f ? len : -len) : glm::vec2(0.0f);
            };
            const glm::vec2 sum = normal(p[(i + count - 1) % count], p[i]) + normal(p[i], p[(i + 1) % count]);
            return sum * 2.0f / std::max(glm::dot(sum, sum), 0.5f);
        };
        const glm::vec4 clear(glm::vec3(rgba), 0.0f);
        const auto put = [&](glm::vec2 at, glm::vec4 c) { vertex(r->impl, at, {0, 0}, c, SOLID); };
        for (int i = 0; i < count; i++) {
            const int k = (i + 1) % count;
            const glm::vec2 oi = out(i) * 0.5f, ok = out(k) * 0.5f;
            put(mid, rgba); put(p[i] - oi, rgba); put(p[k] - ok, rgba);
            put(p[i] - oi, rgba); put(p[i] + oi, clear); put(p[k] + ok, clear);
            put(p[i] - oi, rgba); put(p[k] + ok, clear); put(p[k] - ok, rgba);
        }
    }

    void renderer_ui_text(Renderer* r, float x, float y, float scale, glm::vec4 rgba, const char* text, const char* font) {
        const FontFamily* fam = family(r, font);
        if (!fam || !text) return;
        const font::Font* f = size_for(fam, scale * TEXT_BASE_PX);
        open_range(r->impl, f);
        const float k = scale * TEXT_BASE_PX / f->bake_px;   // baked pixels -> window pixels
        const float inv_w = 1.0f / float(f->atlas_w), inv_h = 1.0f / float(f->atlas_h);
        x = std::round(x);                                   // whole pixels: sharper
        float cx = x;
        float baseline = y + f->ascent * k;
        const char* p = text;
        for (Uint32 cp; (cp = SDL_StepUTF8(&p, nullptr)) != 0;) {
            if (cp == '\n') { cx = x; baseline += f->line_height * k; continue; }
            if (cp < 32) continue;
            const font::Glyph& g = font::font_glyph(f, cp);
            if (g.x1 > g.x0 && g.y1 > g.y0) {
                const glm::vec2 lo(cx + g.xoff * k, std::round(baseline) + g.yoff * k);
                quad(r->impl, lo, lo + glm::vec2(g.x1 - g.x0, g.y1 - g.y0) * k, {g.x0 * inv_w, g.y0 * inv_h}, {g.x1 * inv_w, g.y1 * inv_h},
                     {rgba, rgba, rgba, rgba}, GLYPH);
            }
            cx += g.xadvance * k;
        }
    }

    float renderer_ui_text_width(const Renderer* r, float scale, const char* text, const char* font) {
        const FontFamily* fam = family(r, font);
        if (!fam || !text) return 0.0f;
        const font::Font* f = size_for(fam, scale * TEXT_BASE_PX);
        const float k = scale * TEXT_BASE_PX / f->bake_px;
        float line = 0.0f, widest = 0.0f;
        const char* p = text;
        for (Uint32 cp; (cp = SDL_StepUTF8(&p, nullptr)) != 0;) {
            if (cp == '\n') { line = 0.0f; continue; }
            if (cp < 32) continue;
            line += font::font_glyph(f, cp).xadvance * k;
            widest = std::max(widest, line);
        }
        return widest;
    }
}
