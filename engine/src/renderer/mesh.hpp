#pragma once
#include <vector>
#include <SDL3/SDL.h>
#include "gpu.hpp"
#include "pipelines.hpp"

namespace spaghetti::mesh {
    struct Mesh {
        SDL_GPUBuffer *vertex_buffer;
        SDL_GPUBuffer *index_buffer;
        SDL_GPUBuffer *skin_buffer;   // joints and weights, nullptr for stiff meshes
        uint32_t         index_count;
        glm::vec3        center;   // bounding sphere in model space (frustum culling)
        float            radius;
        // CPU copy of the triangles, kept for building collision shapes (physics::body_create_from_renderable)
        std::vector<glm::vec3> collision_positions;
        std::vector<uint32_t>  collision_indices;
    };

    bool mesh_create(Mesh* m, gpu::GPU* g, const pipelines::Vertex *verts, uint32_t vcount, const uint32_t *idx, uint32_t icount,
                     const pipelines::SkinVertex* skin = nullptr);

    void mesh_destroy(Mesh* m, gpu::GPU* g);

    // Binds the mesh at vertex slot 0 and the per-instance buffer (mat4 per instance) at slot 1.
    // skinned: also its joints and weights at slot 2.
    void mesh_bind(SDL_GPURenderPass* pass, const Mesh* m, SDL_GPUBuffer* instances, uint32_t instance_offset_bytes, bool skinned = false);
    void mesh_draw_instanced(SDL_GPURenderPass* pass, const Mesh* m, uint32_t instance_count);
}
