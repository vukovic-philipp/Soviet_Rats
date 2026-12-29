#include "pipelines.hpp"

namespace spaghetti::pipelines {
    namespace {
        SDL_GPUVertexAttribute attr(uint32_t loc, uint32_t slot, SDL_GPUVertexElementFormat f, uint32_t off) {
            SDL_GPUVertexAttribute a{};
            a.location = loc; a.buffer_slot = slot; a.format = f; a.offset = off;
            return a;
        }

        void vertex_layout(SDL_GPUVertexBufferDescription* vb, SDL_GPUVertexAttribute* attrs, bool all_attrs, bool skinned, uint32_t* n) {
            vb[0] = {}; vb[0].slot = 0; vb[0].pitch = sizeof(Vertex);       vb[0].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
            vb[1] = {}; vb[1].slot = 1; vb[1].pitch = sizeof(InstanceData); vb[1].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
            vb[2] = {}; vb[2].slot = 2; vb[2].pitch = sizeof(SkinVertex);   vb[2].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
            uint32_t i = 0;
            attrs[i++] = attr(0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, pos));
            if (all_attrs) {
                attrs[i++] = attr(1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, normal));
                attrs[i++] = attr(2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, color));
                attrs[i++] = attr(3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, uv));
            }
            for (uint32_t c = 0; c < 4; c++)   // mat4 = 4 consecutive float4 attributes
                attrs[i++] = attr(4 + c, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, c * 16);
            if (all_attrs) attrs[i++] = attr(9, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(InstanceData, tint));
            if (skinned) {
                attrs[i++] = attr(10, 2, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(SkinVertex, joints));
                attrs[i++] = attr(11, 2, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(SkinVertex, weights));
                attrs[i++] = attr(12, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT4, offsetof(InstanceData, joints));
            }
            *n = i;
        }
    }

    namespace {
        enum class Kind { Scene, Ghost, Outline };

        SDL_GPUGraphicsPipeline* create_color_pipeline(gpu::GPU* g, Kind kind, SDL_GPUSampleCount samples, bool skinned) {
            const bool outline = kind == Kind::Outline;
            SDL_GPUShader *vs = gpu::load_shader(g, skinned ? (outline ? "outline_skinned.vert.spv" : "scene_skinned.vert.spv")
                                                         : (outline ? "outline.vert.spv" : "scene.vert.spv"), SDL_GPU_SHADERSTAGE_VERTEX, 1, 0, skinned);
            SDL_GPUShader *fs = gpu::load_shader(g, outline ? "outline.frag.spv" : "scene.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT,
                                                 outline ? 0 : 2, outline ? 0 : 2);
            if (!vs || !fs) {
                if (vs) SDL_ReleaseGPUShader(g->device, vs);
                if (fs) SDL_ReleaseGPUShader(g->device, fs);
                return nullptr;
            }

            SDL_GPUVertexBufferDescription vb[3];
            SDL_GPUVertexAttribute attrs[16];
            uint32_t n = 0;
            vertex_layout(vb, attrs, !outline, skinned, &n);
            if (outline) attrs[n++] = attr(8, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(Vertex, smooth));

            SDL_GPUColorTargetDescription color_desc{};
            color_desc.format = SDL_GetGPUSwapchainTextureFormat(g->device, g->window);
            if (kind == Kind::Ghost) {
                color_desc.blend_state.enable_blend = true;
                color_desc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
                color_desc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
                color_desc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
                color_desc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
                color_desc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
                color_desc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
            }

            SDL_GPUGraphicsPipelineCreateInfo pi{};
            pi.vertex_shader   = vs;
            pi.fragment_shader = fs;
            pi.primitive_type  = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
            pi.vertex_input_state.vertex_buffer_descriptions = vb;
            pi.vertex_input_state.num_vertex_buffers         = skinned ? 3 : 2;
            pi.vertex_input_state.vertex_attributes          = attrs;
            pi.vertex_input_state.num_vertex_attributes      = n;
            pi.rasterizer_state.fill_mode  = SDL_GPU_FILLMODE_FILL;
            pi.rasterizer_state.cull_mode  = outline ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_BACK;
            pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
            pi.multisample_state.sample_count = samples;
            pi.depth_stencil_state.enable_depth_test  = true;
            pi.depth_stencil_state.enable_depth_write = kind != Kind::Ghost;
            pi.depth_stencil_state.compare_op         = SDL_GPU_COMPAREOP_LESS;
            pi.target_info.color_target_descriptions = &color_desc;
            pi.target_info.num_color_targets         = 1;
            pi.target_info.has_depth_stencil_target  = true;
            pi.target_info.depth_stencil_format      = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

            SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(g->device, &pi);
            if (!pipeline) SDL_Log("Pipeline failed: %s", SDL_GetError());
            SDL_ReleaseGPUShader(g->device, vs);
            SDL_ReleaseGPUShader(g->device, fs);
            return pipeline;
        }
    }

    SDL_GPUGraphicsPipeline* create_scene_pipeline(gpu::GPU* g, SDL_GPUSampleCount samples, bool skinned)   { return create_color_pipeline(g, Kind::Scene, samples, skinned); }
    SDL_GPUGraphicsPipeline* create_ghost_pipeline(gpu::GPU* g, SDL_GPUSampleCount samples, bool skinned)   { return create_color_pipeline(g, Kind::Ghost, samples, skinned); }
    SDL_GPUGraphicsPipeline* create_outline_pipeline(gpu::GPU* g, SDL_GPUSampleCount samples, bool skinned) { return create_color_pipeline(g, Kind::Outline, samples, skinned); }

    SDL_GPUGraphicsPipeline* create_blur_pipeline(gpu::GPU* g) {
        SDL_GPUShader *vs = gpu::load_shader(g, "blur.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX);
        SDL_GPUShader *fs = gpu::load_shader(g, "blur.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
        SDL_GPUGraphicsPipeline *pipeline = nullptr;
        if (vs && fs) {
            SDL_GPUColorTargetDescription color_desc{};
            color_desc.format = SDL_GetGPUSwapchainTextureFormat(g->device, g->window);
            SDL_GPUGraphicsPipelineCreateInfo pi{};
            pi.vertex_shader   = vs;
            pi.fragment_shader = fs;
            pi.primitive_type  = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
            pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
            pi.target_info.color_target_descriptions = &color_desc;
            pi.target_info.num_color_targets         = 1;
            pipeline = SDL_CreateGPUGraphicsPipeline(g->device, &pi);
            if (!pipeline) SDL_Log("Blur pipeline failed: %s", SDL_GetError());
        }
        if (vs) SDL_ReleaseGPUShader(g->device, vs);
        if (fs) SDL_ReleaseGPUShader(g->device, fs);
        return pipeline;
    }

    SDL_GPUGraphicsPipeline* create_shadow_pipeline(gpu::GPU* g, bool skinned) {
        SDL_GPUShader *vs = gpu::load_shader(g, skinned ? "shadow_skinned.vert.spv" : "shadow.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 1, 0, skinned);
        SDL_GPUShader *fs = gpu::load_shader(g, "shadow.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
        if (!vs || !fs) {
            if (vs) SDL_ReleaseGPUShader(g->device, vs);
            if (fs) SDL_ReleaseGPUShader(g->device, fs);
            return nullptr;
        }

        SDL_GPUVertexBufferDescription vb[3];
        SDL_GPUVertexAttribute attrs[16];
        uint32_t n = 0;
        vertex_layout(vb, attrs, false, skinned, &n);

        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader   = vs;
        pi.fragment_shader = fs;
        pi.primitive_type  = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pi.vertex_input_state.vertex_buffer_descriptions = vb;
        pi.vertex_input_state.num_vertex_buffers         = skinned ? 3 : 2;
        pi.vertex_input_state.vertex_attributes          = attrs;
        pi.vertex_input_state.num_vertex_attributes      = n;
        pi.rasterizer_state.fill_mode  = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.cull_mode  = SDL_GPU_CULLMODE_BACK;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.rasterizer_state.enable_depth_bias = true;
        pi.rasterizer_state.depth_bias_constant_factor = 2.0f;
        pi.rasterizer_state.depth_bias_slope_factor    = 2.0f;
        pi.depth_stencil_state.enable_depth_test  = true;
        pi.depth_stencil_state.enable_depth_write = true;
        pi.depth_stencil_state.compare_op         = SDL_GPU_COMPAREOP_LESS;
        pi.target_info.num_color_targets         = 0;
        pi.target_info.has_depth_stencil_target  = true;
        pi.target_info.depth_stencil_format      = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

        SDL_GPUGraphicsPipeline *pipeline = SDL_CreateGPUGraphicsPipeline(g->device, &pi);
        if (!pipeline) SDL_Log("Shadow pipeline failed: %s", SDL_GetError());
        SDL_ReleaseGPUShader(g->device, vs);
        SDL_ReleaseGPUShader(g->device, fs);
        return pipeline;
    }
}
