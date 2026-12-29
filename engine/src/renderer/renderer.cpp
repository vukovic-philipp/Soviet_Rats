#include "renderer_impl.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <string>

namespace spaghetti::renderer {
    static_assert(sizeof(pipelines::Vertex) == 56, "Vertex must be tightly packed");
    static_assert(sizeof(pipelines::InstanceData) == 96, "mat4 + tint + joints");

    namespace {
        struct Frustum { glm::vec4 planes[6]; };

        // Gribb/Hartmann plane extraction for a 0..1 clip-space depth range.
        Frustum frustum_from(const glm::mat4& m) {
            auto row = [&](int i) { return glm::vec4(m[0][i], m[1][i], m[2][i], m[3][i]); };
            Frustum f;
            f.planes[0] = row(3) + row(0);   // left
            f.planes[1] = row(3) - row(0);   // right
            f.planes[2] = row(3) + row(1);   // bottom
            f.planes[3] = row(3) - row(1);   // top
            f.planes[4] = row(2);            // near
            f.planes[5] = row(3) - row(2);   // far
            for (glm::vec4& p : f.planes) p /= glm::length(glm::vec3(p));
            return f;
        }

        bool sphere_visible(const Frustum& f, glm::vec3 c, float radius) {
            for (const glm::vec4& p : f.planes)
                if (glm::dot(glm::vec3(p), c) + p.w < -radius) return false;
            return true;
        }

        void add_to_ranges(std::vector<DrawRange>* ranges, RegisteredModel* m, uint32_t index, bool posed) {
            if (!ranges->empty() && ranges->back().model == m && ranges->back().posed == posed && ranges->back().first + ranges->back().count == index) ranges->back().count++;
            else ranges->push_back({m, index, 1, posed});
        }

        // Orthographic view-projection of the sun, centred on the camera and snapped to shadow texels.
        float shadow_depth(const Renderer* r) { return 2.0f * r->settings.shadow_extent + 150.0f; }

        glm::mat4 shadow_matrix(const Renderer* r, glm::vec3 to_light, glm::vec3 focus) {
            const float R = r->settings.shadow_extent;
            const float D = R + 50.0f;
            const glm::vec3 L = glm::normalize(to_light);
            const glm::vec3 up = std::fabs(L.y) > 0.99f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);

            const glm::mat3 basis = glm::mat3(glm::lookAt(L * D, glm::vec3(0.0f), up));
            const float texel = 2.0f * R / float(r->impl->shadow_map.w);
            glm::vec3 p = basis * focus;                    // focus in light space
            p.x = std::floor(p.x / texel) * texel;          // stops the shadows shimmering as the camera moves
            p.y = std::floor(p.y / texel) * texel;
            focus = glm::transpose(basis) * p;

            const glm::mat4 view = glm::lookAt(focus + L * D, focus, up);
            const glm::mat4 proj = glm::orthoRH_ZO(-R, R, -R, R, 0.1f, shadow_depth(r));
            return proj * view;
        }

        void release_scene_pipelines(Renderer::Impl* im) {
            for (auto* pair : {&im->pipeline, &im->outline_pipeline, &im->ghost_pipeline})
                for (SDL_GPUGraphicsPipeline*& p : *pair) {
                    if (p) SDL_ReleaseGPUGraphicsPipeline(im->gpu.device, p);
                    p = nullptr;
                }
        }

        // The pipelines of the main pass are tied to its number of samples.
        bool create_scene_pipelines(Renderer::Impl* im, int samples) {
            release_scene_pipelines(im);
            im->samples = samples;
            const auto count = SDL_GPUSampleCount(std::countr_zero(unsigned(samples)));      // 1, 2, 4, 8 -> 0, 1, 2, 3
            bool ok = true;
            for (int k = 0; k < 2; k++) {
                im->pipeline[k] = pipelines::create_scene_pipeline(&im->gpu, count, k);
                im->outline_pipeline[k] = pipelines::create_outline_pipeline(&im->gpu, count, k);
                im->ghost_pipeline[k] = pipelines::create_ghost_pipeline(&im->gpu, count, k);
                ok = ok && im->pipeline[k] && im->outline_pipeline[k] && im->ghost_pipeline[k];
            }
            return ok;
        }

        // Settings that need new GPU objects take effect here, between two frames.
        void apply_settings(Renderer* r) {
            Renderer::Impl* im = r->impl;
            if (r->settings.samples != im->samples_asked) {
                im->samples_asked = r->settings.samples;
                const int samples = gpu::supported_samples(&im->gpu, r->settings.samples);
                if (samples != im->samples && !create_scene_pipelines(im, samples)) create_scene_pipelines(im, 1);
            }
            if (r->settings.vsync != im->vsync) {
                im->vsync = r->settings.vsync;
                SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;
                if (!im->vsync)
                    for (SDL_GPUPresentMode m : {SDL_GPU_PRESENTMODE_IMMEDIATE, SDL_GPU_PRESENTMODE_MAILBOX})
                        if (mode == SDL_GPU_PRESENTMODE_VSYNC && SDL_WindowSupportsGPUPresentMode(im->gpu.device, im->gpu.window, m)) mode = m;
                if (!SDL_SetGPUSwapchainParameters(im->gpu.device, im->gpu.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode))
                    SDL_Log("Present mode failed: %s", SDL_GetError());
            }
            const uint32_t size = uint32_t(std::clamp(r->settings.shadow_map_size, 256, 8192));
            gpu::depth_ensure(&im->shadow_map, &im->gpu, size, size, true);
        }
    }

    bool renderer_create(Renderer* r, const char* name, bool hidden) {
        r->impl = new Renderer::Impl();
        if (!gpu::gpu_init(&r->impl->gpu, name, 1280, 720, hidden)) {
            SDL_Log("renderer_create: GPU init failed");
            renderer_destroy(r);
            return false;
        }

        r->impl->samples_asked = r->settings.samples;
        if (!create_scene_pipelines(r->impl, gpu::supported_samples(&r->impl->gpu, r->settings.samples))) { SDL_Log("renderer_create: scene pipeline failed (are the shaders compiled?)"); renderer_destroy(r); return false; }

        for (int k = 0; k < 2; k++) r->impl->shadow_pipeline[k] = pipelines::create_shadow_pipeline(&r->impl->gpu, k);
        if (!r->impl->shadow_pipeline[0] || !r->impl->shadow_pipeline[1]) { SDL_Log("renderer_create: shadow pipeline failed"); renderer_destroy(r); return false; }

        r->impl->text_pipeline = text_pipeline_create(&r->impl->gpu);
        if (!r->impl->text_pipeline) { SDL_Log("renderer_create: text pipeline failed"); renderer_destroy(r); return false; }

        if (!gpu::depth_ensure(&r->impl->shadow_map, &r->impl->gpu, uint32_t(r->settings.shadow_map_size), uint32_t(r->settings.shadow_map_size), true)) {
            SDL_Log("renderer_create: shadow map failed");
            renderer_destroy(r);
            return false;
        }

        SDL_GPUSamplerCreateInfo si{};
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_NEAREST;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        r->impl->shadow_sampler = SDL_CreateGPUSampler(r->impl->gpu.device, &si);
        if (!r->impl->shadow_sampler) {
            SDL_Log("renderer_create: shadow sampler failed: %s", SDL_GetError());
            renderer_destroy(r);
            return false;
        }

        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        r->impl->blur_sampler = SDL_CreateGPUSampler(r->impl->gpu.device, &si);
        r->impl->blur_pipeline = pipelines::create_blur_pipeline(&r->impl->gpu);      // without them things just stay sharp

        // Default lighting: a sun (light 0, casts shadows).
        Light sun;
        sun.vec = glm::normalize(glm::vec3(0.5f, 1.0f, 0.7f));
        sun.color = glm::vec3(0.62f, 0.58f, 0.5f);
        renderer_add_light(r, sun);
        return true;
    }

    SDL_Window* renderer_window(const Renderer* r) { return r->impl ? r->impl->gpu.window : nullptr; }

    int renderer_max_samples(const Renderer* r) { return r->impl ? gpu::supported_samples(&r->impl->gpu, 8) : 1; }

    void renderer_destroy(Renderer* r) {
        if (!r->impl) return;
        if (r->impl->gpu.device) SDL_WaitForGPUIdle(r->impl->gpu.device);
        gpu::dynbuf_destroy(&r->impl->instances, &r->impl->gpu);
        gpu::dynbuf_destroy(&r->impl->joints, &r->impl->gpu);
        text_destroy_all(r->impl);
        if (r->impl->text_pipeline) SDL_ReleaseGPUGraphicsPipeline(r->impl->gpu.device, r->impl->text_pipeline);
        if (r->impl->shadow_sampler) SDL_ReleaseGPUSampler(r->impl->gpu.device, r->impl->shadow_sampler);
        for (SDL_GPUGraphicsPipeline* p : r->impl->shadow_pipeline)
            if (p) SDL_ReleaseGPUGraphicsPipeline(r->impl->gpu.device, p);
        if (r->impl->gpu.device) release_scene_pipelines(r->impl);
        if (r->impl->blur_pipeline) SDL_ReleaseGPUGraphicsPipeline(r->impl->gpu.device, r->impl->blur_pipeline);
        if (r->impl->blur_sampler) SDL_ReleaseGPUSampler(r->impl->gpu.device, r->impl->blur_sampler);
        gpu::color_destroy(&r->impl->msaa, &r->impl->gpu);
        gpu::color_destroy(&r->impl->sharp, &r->impl->gpu);
        gpu::color_destroy(&r->impl->inset_msaa, &r->impl->gpu);
        gpu::color_destroy(&r->impl->inset_picture, &r->impl->gpu);
        gpu::depth_destroy(&r->impl->inset_depth, &r->impl->gpu);
        gpu::depth_destroy(&r->impl->shadow_map, &r->impl->gpu);
        gpu::depth_destroy(&r->impl->depth, &r->impl->gpu);
        gpu::gpu_shutdown(&r->impl->gpu);
        delete r->impl;
        r->impl = nullptr;
    }

    void renderer_add_renderable(Renderer* r, Renderable* renderable) {
        renderable_snap(renderable, renderable->position, renderable->rotation);
        r->impl->renderables.push_back(renderable);
    }

    void renderer_remove_renderable(Renderer* r, Renderable* renderable) {
        std::erase(r->impl->renderables, renderable);
    }

    void renderer_set_camera(Renderer* r, glm::vec3 pos, float yaw, float pitch) {
        r->impl->cam_pos = pos;
        r->impl->cam_yaw = yaw;
        r->impl->cam_pitch = pitch;
    }

    int renderer_add_light(Renderer* r, const Light& l) {
        if (r->impl->light_count >= MAX_LIGHTS) return -1;
        r->impl->lights[r->impl->light_count] = l;
        return r->impl->light_count++;
    }

    void renderer_clear_lights(Renderer* r) { r->impl->light_count = 0; }
    void renderer_keep_lights(Renderer* r, int count) { if (int(r->impl->light_count) > count) r->impl->light_count = count; }

    namespace {
        glm::mat4 camera_matrix(const Renderer* r, float aspect, glm::vec3* forward_out) {
            const glm::vec3 eye = r->impl->cam_pos;
            const glm::vec3 forward(
                cosf(r->impl->cam_pitch) * sinf(r->impl->cam_yaw),
                sinf(r->impl->cam_pitch),
                -cosf(r->impl->cam_pitch) * cosf(r->impl->cam_yaw));
            if (forward_out) *forward_out = forward;
            const glm::mat4 view = glm::lookAt(eye, eye + forward, glm::vec3(0, 1, 0));
            const glm::mat4 proj = glm::perspective(glm::radians(r->settings.fov_deg), aspect,
                                                    r->settings.near_plane, r->settings.far_plane);
            return proj * view;
        }

        bool any_of_kind(const std::vector<DrawRange>& ranges, bool posed) {
            return std::any_of(ranges.begin(), ranges.end(), [&](const DrawRange& d) { return d.posed == posed; });
        }

        // Binds the pipeline for stiff or posed models. False if nothing needs it.
        bool bind_kind(Renderer* r, SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* const (&pair)[2], const std::vector<DrawRange>& ranges, bool posed) {
            if (!any_of_kind(ranges, posed)) return false;
            SDL_BindGPUGraphicsPipeline(pass, pair[posed]);
            if (posed) SDL_BindGPUVertexStorageBuffers(pass, 0, &r->impl->joints.buf, 1);
            return true;
        }

        // Shape only: shadows and outlines.
        void draw_shapes(Renderer* r, SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* const (&pair)[2],
                         const std::vector<DrawRange>& ranges, uint32_t base_bytes) {
            for (bool posed : {false, true}) {
                if (!bind_kind(r, pass, pair, ranges, posed)) continue;
                for (const DrawRange& dr : ranges) {
                    if (dr.posed != posed) continue;
                    mesh::mesh_bind(pass, dr.model->mesh, r->impl->instances.buf,
                                    base_bytes + dr.first * uint32_t(sizeof(pipelines::InstanceData)), posed);
                    mesh::mesh_draw_instanced(pass, dr.model->mesh, dr.count);
                    r->stats.draw_calls++;
                }
            }
        }

        void draw_ranges(Renderer* r, SDL_GPUCommandBuffer* cmd, SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* const (&pair)[2],
                         const std::vector<DrawRange>& ranges, uint32_t base_bytes, bool posed) {
            if (!bind_kind(r, pass, pair, ranges, posed)) return;
            for (const DrawRange& dr : ranges) {
                const RegisteredModel* rm = dr.model;
                if (!rm->tex || dr.posed != posed) continue;
                SDL_GPUTextureSamplerBinding binds[2] = {
                    { rm->tex->tex, rm->tex->sampler },
                    { r->impl->shadow_map.tex, r->impl->shadow_sampler },
                };
                SDL_BindGPUFragmentSamplers(pass, 0, binds, 2);
                MaterialUBO mat { rm->material.base_color, glm::vec4(rm->material.roughness, rm->material.specular, 0, 0) };
                SDL_PushGPUFragmentUniformData(cmd, 1, &mat, sizeof(mat));
                mesh::mesh_bind(pass, rm->mesh, r->impl->instances.buf,
                                base_bytes + dr.first * uint32_t(sizeof(pipelines::InstanceData)), posed);
                mesh::mesh_draw_instanced(pass, rm->mesh, dr.count);
                r->stats.draw_calls++;
            }
        }

        // The inset picture, into a texture of its own. False if there is none to show.
        bool draw_inset(Renderer* r, const gpu::Frame& f, SDL_GPUSampleCount samples, uint32_t base_bytes) {
            Renderer::Impl& im = *r->impl;
            const uint32_t w = uint32_t(im.inset_size.x), h = uint32_t(im.inset_size.y);
            const bool smooth = im.samples > 1;
            if (!im.blur_sampler || !gpu::color_ensure(&im.inset_picture, &im.gpu, w, h, SDL_GPU_SAMPLECOUNT_1, true)
                || !gpu::depth_ensure(&im.inset_depth, &im.gpu, w, h, false, samples)
                || (smooth && !gpu::color_ensure(&im.inset_msaa, &im.gpu, w, h, samples))) return false;
            const Inset& in = im.inset;
            const glm::mat4 vp = glm::perspective(glm::radians(in.fov_deg), float(w) / float(h), 0.1f, 200.0f)
                               * glm::lookAt(in.eye, in.target, glm::vec3(0, 1, 0));
            FrameUBO frame{};
            frame.light_vp = glm::mat4(1.0f);
            frame.ambient = glm::vec4(in.ambient, 0.0f);
            frame.cam_pos = glm::vec4(in.eye, 1.0f);
            frame.params = glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
            frame.lights[0].pos_type = glm::vec4(glm::normalize(in.sun.vec), 0.0f);
            frame.lights[0].color_range = glm::vec4(in.sun.color * in.sun.intensity, 0.0f);
            SDL_PushGPUFragmentUniformData(f.cmd, 0, &frame, sizeof(frame));

            const gpu::Frame into{f.cmd, im.inset_picture.tex, w, h};
            SDL_GPURenderPass* pass = gpu::begin_main_pass(&into, smooth ? &im.inset_msaa : nullptr, &im.inset_depth,
                                                           SDL_FColor{in.background.r, in.background.g, in.background.b, 1.0f});
            if (!im.ranges_inset.empty()) {
                SDL_PushGPUVertexUniformData(f.cmd, 0, &vp, sizeof(vp));
                for (bool posed : {false, true}) draw_ranges(r, f.cmd, pass, im.pipeline, im.ranges_inset, base_bytes, posed);
                const struct { glm::mat4 vp; glm::vec4 cam; } outline{vp, glm::vec4(in.eye, 1.0f)};
                SDL_PushGPUVertexUniformData(f.cmd, 0, &outline, sizeof(outline));
                draw_shapes(r, pass, im.outline_pipeline, im.ranges_inset_outline, base_bytes);
            }
            SDL_EndGPURenderPass(pass);
            return true;
        }

        void save_screenshot(Renderer* r, SDL_GPUTransferBuffer* tb, uint32_t w, uint32_t h, SDL_GPUTextureFormat format) {
            void* pixels = SDL_MapGPUTransferBuffer(r->impl->gpu.device, tb, false);
            if (!pixels) return;
            const bool bgra = format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
            SDL_Surface* s = SDL_CreateSurfaceFrom(int(w), int(h), bgra ? SDL_PIXELFORMAT_BGRA32 : SDL_PIXELFORMAT_RGBA32,
                                                   pixels, int(w) * 4);
            if (!s || !SDL_SaveBMP(s, r->impl->screenshot_path.c_str()))
                SDL_Log("screenshot failed: %s", SDL_GetError());
            SDL_DestroySurface(s);
            SDL_UnmapGPUTransferBuffer(r->impl->gpu.device, tb);
        }
    }

    void renderer_ui_size(const Renderer* r, float* w, float* h) {
        int iw = 1280, ih = 720;
        SDL_GetWindowSizeInPixels(r->impl->gpu.window, &iw, &ih);
        *w = float(iw);
        *h = float(ih);
    }

    bool renderer_project(const Renderer* r, glm::vec3 world, float* x, float* y) {
        float w, h;
        renderer_ui_size(r, &w, &h);
        if (h <= 0.0f) return false;
        const glm::vec4 c = camera_matrix(r, w / h, nullptr) * glm::vec4(world, 1.0f);
        if (c.w <= 0.01f) return false;
        *x = (c.x / c.w * 0.5f + 0.5f) * w;
        *y = (0.5f - c.y / c.w * 0.5f) * h;
        return true;
    }

    void renderer_request_screenshot(Renderer* r, const char* path) { r->impl->screenshot_path = path; }

    void renderer_frame_tick(Renderer* r, float alpha) {
        SDL_GPUDevice* device = r->impl->gpu.device;
        apply_settings(r);
        gpu::Frame f = gpu::frame_begin(&r->impl->gpu);
        r->stats = {};
        r->stats.samples = r->impl->samples;

        // For a screenshot the frame goes into our own texture, then to the window (if there is one).
        SDL_GPUTexture* swapchain = f.color;
        SDL_GPUTexture* capture = nullptr;
        SDL_GPUTransferBuffer* download = nullptr;
        const SDL_GPUTextureFormat format = SDL_GetGPUSwapchainTextureFormat(device, r->impl->gpu.window);
        if (!r->impl->screenshot_path.empty()) {
            float w, h;
            renderer_ui_size(r, &w, &h);
            if (swapchain) { w = float(f.w); h = float(f.h); }
            f.w = uint32_t(w);
            f.h = uint32_t(h);
            SDL_GPUTextureCreateInfo ti{};
            ti.type = SDL_GPU_TEXTURETYPE_2D;
            ti.format = format;
            ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
            ti.width = f.w;
            ti.height = f.h;
            ti.layer_count_or_depth = 1;
            ti.num_levels = 1;
            capture = SDL_CreateGPUTexture(device, &ti);
            SDL_GPUTransferBufferCreateInfo tbi{};
            tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
            tbi.size = f.w * f.h * 4;
            download = SDL_CreateGPUTransferBuffer(device, &tbi);
            if (capture && download) f.color = capture;
        }

        const bool smooth = r->impl->samples > 1;
        const auto samples = smooth ? SDL_GPUSampleCount(std::countr_zero(unsigned(r->impl->samples))) : SDL_GPU_SAMPLECOUNT_1;
        if (f.color && depth_ensure(&r->impl->depth, &r->impl->gpu, f.w, f.h, false, samples)
            && (!smooth || gpu::color_ensure(&r->impl->msaa, &r->impl->gpu, f.w, f.h, samples))) {
            const float aspect = static_cast<float>(f.w) / static_cast<float>(f.h);
            const glm::vec3 eye = r->impl->cam_pos;
            glm::vec3 forward;
            const glm::mat4 vp = camera_matrix(r, aspect, &forward);
            const Frustum frustum = frustum_from(vp);

            // --- gather: sort by model, build instance lists (shadow casters, visible, translucent) ---
            auto& im = *r->impl;
            im.sorted.clear();
            for (Renderable* rd : im.renderables)
                if (rd->visible && rd->model && rd->model->mesh && (!rd->inset || im.inset_on)) im.sorted.push_back(rd);
            std::stable_sort(im.sorted.begin(), im.sorted.end(),
                             [](const Renderable* a, const Renderable* b) { return a->model < b->model; });

            im.inst_all.clear(); im.inst_visible.clear(); im.inst_ghost.clear(); im.inst_inset.clear(); im.joint_matrices.clear();
            im.ranges_all.clear(); im.ranges_visible.clear(); im.ranges_outline.clear(); im.ranges_ghost.clear();
            im.ranges_inset.clear(); im.ranges_inset_outline.clear();
            for (Renderable* rd : im.sorted) {
                const glm::vec3 pos = glm::mix(rd->prev_position, rd->position, alpha);
                const glm::quat rot = glm::slerp(rd->prev_rotation, rd->rotation, alpha);
                const glm::vec3 scale = rd->stretch * rd->scale;
                const glm::mat4 model = glm::translate(glm::mat4(1.0f), pos) * glm::mat4_cast(rot)
                                      * glm::scale(glm::mat4(1.0f), scale);
                const mesh::Mesh* m = rd->model->mesh;
                const bool posed = m->skin_buffer && rd->joints && rd->model->skeleton && rd->joints->size() == rd->model->skeleton->joints.size();
                const pipelines::InstanceData data{model, rd->soft ? glm::vec4(glm::vec3(rd->tint), -rd->tint.a) : rd->tint, glm::uvec4(uint32_t(im.joint_matrices.size()), 0, 0, 0)};
                if (posed) im.joint_matrices.insert(im.joint_matrices.end(), rd->joints->begin(), rd->joints->end());
                if (rd->inset) {
                    add_to_ranges(&im.ranges_inset, rd->model, uint32_t(im.inst_inset.size()), posed);
                    if (rd->outline && r->settings.outlines_enabled) add_to_ranges(&im.ranges_inset_outline, rd->model, uint32_t(im.inst_inset.size()), posed);
                    im.inst_inset.push_back(data);
                    continue;
                }
                const bool ghost = rd->soft || rd->tint.a < 0.999f;
                const float radius = m->radius * std::max({scale.x, scale.y, scale.z}) * (posed ? 1.5f : 1.0f);      // limbs reach out
                const bool seen = sphere_visible(frustum, glm::vec3(model * glm::vec4(m->center, 1.0f)), radius);

                if (!ghost) {
                    add_to_ranges(&im.ranges_all, rd->model, uint32_t(im.inst_all.size()), posed);
                    im.inst_all.push_back(data);
                }
                if (!seen) { r->stats.culled++; continue; }
                if (ghost) {
                    add_to_ranges(&im.ranges_ghost, rd->model, uint32_t(im.inst_ghost.size()), posed);
                    im.inst_ghost.push_back(data);
                } else {
                    add_to_ranges(&im.ranges_visible, rd->model, uint32_t(im.inst_visible.size()), posed);
                    if (rd->outline && r->settings.outlines_enabled && glm::distance(pos, eye) < r->settings.outline_distance) add_to_ranges(&im.ranges_outline, rd->model, uint32_t(im.inst_visible.size()), posed);
                    im.inst_visible.push_back(data);
                }
                r->stats.drawn++;
            }

            // --- upload instances: [all][visible][ghost][inset] ---
            const uint32_t all_bytes = uint32_t(im.inst_all.size() * sizeof(pipelines::InstanceData));
            const uint32_t vis_bytes = uint32_t(im.inst_visible.size() * sizeof(pipelines::InstanceData));
            const uint32_t ghost_bytes = uint32_t(im.inst_ghost.size() * sizeof(pipelines::InstanceData));
            const uint32_t inset_bytes = uint32_t(im.inst_inset.size() * sizeof(pipelines::InstanceData));
            const uint32_t total = all_bytes + vis_bytes + ghost_bytes + inset_bytes;
            const uint32_t joint_bytes = uint32_t(im.joint_matrices.size() * sizeof(glm::mat4));
            const bool have_joints = joint_bytes == 0
                || gpu::dynbuf_reserve(&im.joints, &im.gpu, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, joint_bytes);
            if (joint_bytes && have_joints) {
                std::memcpy(gpu::dynbuf_map(&im.joints, &im.gpu), im.joint_matrices.data(), joint_bytes);
                gpu::dynbuf_upload(&im.joints, &im.gpu, f.cmd, joint_bytes);
            }
            const bool have_instances = total > 0 && have_joints
                && gpu::dynbuf_reserve(&im.instances, &im.gpu, SDL_GPU_BUFFERUSAGE_VERTEX, total);
            if (have_instances) {
                auto* dst = static_cast<uint8_t*>(gpu::dynbuf_map(&im.instances, &im.gpu));
                if (all_bytes) std::memcpy(dst, im.inst_all.data(), all_bytes);
                if (vis_bytes) std::memcpy(dst + all_bytes, im.inst_visible.data(), vis_bytes);
                if (ghost_bytes) std::memcpy(dst + all_bytes + vis_bytes, im.inst_ghost.data(), ghost_bytes);
                if (inset_bytes) std::memcpy(dst + all_bytes + vis_bytes + ghost_bytes, im.inst_inset.data(), inset_bytes);
                gpu::dynbuf_upload(&im.instances, &im.gpu, f.cmd, total);
            }

            // --- upload overlay quads ---
            const uint32_t text_bytes = uint32_t(im.text_vertices.size() * sizeof(TextVertex));
            const bool have_text = text_bytes > 0
                && gpu::dynbuf_reserve(&im.text_buffer, &im.gpu, SDL_GPU_BUFFERUSAGE_VERTEX, text_bytes);
            if (have_text) {
                std::memcpy(gpu::dynbuf_map(&im.text_buffer, &im.gpu), im.text_vertices.data(), text_bytes);
                gpu::dynbuf_upload(&im.text_buffer, &im.gpu, f.cmd, text_bytes);
            }

            // --- uniforms shared by the frame ---
            const bool have_sun = im.light_count > 0 && im.lights[0].type == Light::Directional;
            const bool shadows = r->settings.shadows_enabled && have_sun && have_instances && all_bytes > 0;
            glm::mat4 light_vp(1.0f);
            if (shadows) {
                const glm::vec3 focus = eye + glm::vec3(forward.x, 0.0f, forward.z) * (r->settings.shadow_extent * 0.5f);
                light_vp = shadow_matrix(r, im.lights[0].vec, focus);
            }

            FrameUBO frame {};
            frame.light_vp = light_vp;
            frame.ambient = glm::vec4(r->settings.ambient, 0.0f);
            frame.cam_pos = glm::vec4(eye, 1.0f);
            frame.params = glm::vec4(float(im.light_count), shadows ? 1.0f : 0.0f,
                                     1.0f / float(im.shadow_map.w),
                                     0.02f / shadow_depth(r));   // 2 cm: more, and things seem to hover over their shadows
            frame.fog = glm::vec4(r->settings.sky, r->settings.fog_distance);
            for (int i = 0; i < im.light_count; i++) {
                const Light& l = im.lights[i];
                const glm::vec3 vec = l.type == Light::Directional ? glm::normalize(l.vec) : l.vec;
                frame.lights[i].pos_type = glm::vec4(vec, l.type == Light::Directional ? 0.0f : 1.0f);
                frame.lights[i].color_range = glm::vec4(l.color * l.intensity, l.range);
            }
            SDL_PushGPUFragmentUniformData(f.cmd, 0, &frame, sizeof(frame));

            // --- shadow pass (with shadows off the map is only cleared, so it has defined contents) ---
            SDL_GPURenderPass* sp = gpu::begin_depth_pass(f.cmd, &im.shadow_map);
            if (shadows) {
                SDL_PushGPUVertexUniformData(f.cmd, 0, &light_vp, sizeof(light_vp));
                draw_shapes(r, sp, im.shadow_pipeline, im.ranges_all, 0);
            }
            SDL_EndGPURenderPass(sp);

            // --- main pass ---
            const glm::vec3 sky = r->settings.sky;
            const float blur = std::clamp(r->settings.blur, 0.0f, 1.0f);
            const bool blurred = blur > 0.005f && im.blur_pipeline && im.blur_sampler
                && gpu::color_ensure(&im.sharp, &im.gpu, f.w, f.h, SDL_GPU_SAMPLECOUNT_1, true);
            gpu::Frame scene = f;
            if (blurred) scene.color = im.sharp.tex;
            SDL_GPURenderPass *pass = begin_main_pass(&scene, smooth ? &im.msaa : nullptr, &im.depth, SDL_FColor{sky.r, sky.g, sky.b, 1.0f});
            if (have_instances) {
                SDL_PushGPUVertexUniformData(f.cmd, 0, &vp, sizeof(vp));
                for (bool posed : {false, true}) draw_ranges(r, f.cmd, pass, im.pipeline, im.ranges_visible, all_bytes, posed);

                struct { glm::mat4 vp; glm::vec4 cam; } outline{vp, glm::vec4(eye, 1.0f)};
                SDL_PushGPUVertexUniformData(f.cmd, 0, &outline, sizeof(outline));
                draw_shapes(r, pass, im.outline_pipeline, im.ranges_outline, all_bytes);

                SDL_PushGPUVertexUniformData(f.cmd, 0, &vp, sizeof(vp));
                for (bool posed : {false, true}) draw_ranges(r, f.cmd, pass, im.ghost_pipeline, im.ranges_ghost, all_bytes + vis_bytes, posed);
            }

            SDL_EndGPURenderPass(pass);

            if (blurred) {
                pass = gpu::begin_overlay_pass(&f);
                SDL_BindGPUGraphicsPipeline(pass, im.blur_pipeline);
                const SDL_GPUTextureSamplerBinding sharp{im.sharp.tex, im.blur_sampler};
                SDL_BindGPUFragmentSamplers(pass, 0, &sharp, 1);
                const glm::vec2 radius(0.016f * blur / aspect, 0.016f * blur);
                const glm::vec2 apart = r->settings.double_vision * 0.5f * blur;
                const struct { glm::vec4 size, params; } ubo{{radius, apart.x / aspect, apart.y}, {blur, 0, 0, 0}};
                SDL_PushGPUFragmentUniformData(f.cmd, 0, &ubo, sizeof(ubo));
                SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
                r->stats.draw_calls++;
                SDL_EndGPURenderPass(pass);
            }

            const bool have_inset = im.inset_on && (have_instances || total == 0) && draw_inset(r, f, samples, all_bytes + vis_bytes + ghost_bytes);

            // --- 2D overlay, on top of the finished picture: its shapes and letters smooth their own edges ---
            if (have_text) {
                pass = gpu::begin_overlay_pass(&f);
                SDL_BindGPUGraphicsPipeline(pass, im.text_pipeline);
                const glm::vec2 screen(float(f.w), float(f.h));
                SDL_PushGPUVertexUniformData(f.cmd, 0, &screen, sizeof(screen));
                const SDL_GPUBufferBinding vb{ im.text_buffer.buf, 0 };
                SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
                for (const TextRange& tr : im.text_ranges) {
                    if (tr.picture && !have_inset) continue;
                    const SDL_GPUTextureSamplerBinding atlas = tr.picture ? SDL_GPUTextureSamplerBinding{ im.inset_picture.tex, im.blur_sampler }
                                                                          : SDL_GPUTextureSamplerBinding{ tr.font->atlas, tr.font->sampler };
                    SDL_BindGPUFragmentSamplers(pass, 0, &atlas, 1);
                    SDL_DrawGPUPrimitives(pass, tr.count, 1, tr.first, 0);
                    r->stats.draw_calls++;
                }
                SDL_EndGPURenderPass(pass);
            }
        }
        r->impl->text_vertices.clear();
        r->impl->text_ranges.clear();
        r->impl->ui_angle = 0.0f;
        r->impl->inset_on = false;

        if (capture && download && f.color == capture) {
            SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(f.cmd);
            SDL_GPUTextureRegion src{};
            src.texture = capture;
            src.w = f.w;
            src.h = f.h;
            src.d = 1;
            SDL_GPUTextureTransferInfo dst{};
            dst.transfer_buffer = download;
            SDL_DownloadFromGPUTexture(copy, &src, &dst);
            SDL_EndGPUCopyPass(copy);
            if (swapchain) {
                SDL_GPUBlitInfo blit{};
                blit.source.texture = capture;
                blit.source.w = f.w;
                blit.source.h = f.h;
                blit.destination.texture = swapchain;
                blit.destination.w = f.w;
                blit.destination.h = f.h;
                SDL_BlitGPUTexture(f.cmd, &blit);
            }
            SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(f.cmd);
            if (fence) {
                SDL_WaitForGPUFences(device, true, &fence, 1);
                SDL_ReleaseGPUFence(device, fence);
                save_screenshot(r, download, f.w, f.h, format);
            }
            r->impl->screenshot_path.clear();
        } else {
            frame_end(&f);
        }
        if (capture) SDL_ReleaseGPUTexture(device, capture);
        if (download) SDL_ReleaseGPUTransferBuffer(device, download);
    }
}
