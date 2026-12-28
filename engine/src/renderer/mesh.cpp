#include "mesh.hpp"
#include <cstring>
#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace spaghetti::mesh {

    bool mesh_create(Mesh* m, gpu::GPU* g, const pipelines::Vertex *verts, uint32_t vcount, const uint32_t *idx, uint32_t icount,
                     const pipelines::SkinVertex* skin) {
    *m = {};
    const uint32_t vbytes = vcount * sizeof(pipelines::Vertex);
    const uint32_t ibytes = icount * sizeof(uint32_t);
    const uint32_t sbytes = skin ? vcount * uint32_t(sizeof(pipelines::SkinVertex)) : 0;

    SDL_GPUBufferCreateInfo vbi{};
    vbi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    vbi.size  = vbytes;
    m->vertex_buffer = SDL_CreateGPUBuffer(g->device, &vbi);

    SDL_GPUBufferCreateInfo ibi{};
    ibi.usage = SDL_GPU_BUFFERUSAGE_INDEX;
    ibi.size  = ibytes;
    m->index_buffer = SDL_CreateGPUBuffer(g->device, &ibi);

    if (skin) {
        SDL_GPUBufferCreateInfo sbi{};
        sbi.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        sbi.size  = sbytes;
        m->skin_buffer = SDL_CreateGPUBuffer(g->device, &sbi);
    }

    SDL_GPUTransferBufferCreateInfo tbi{};
    tbi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbi.size  = vbytes + ibytes + sbytes;
    SDL_GPUTransferBuffer *transfer = SDL_CreateGPUTransferBuffer(g->device, &tbi);

    if (!m->vertex_buffer || !m->index_buffer || !transfer || (skin && !m->skin_buffer)) {
        SDL_Log("Mesh create failed: %s", SDL_GetError());
        if (transfer) SDL_ReleaseGPUTransferBuffer(g->device, transfer);
        mesh_destroy(m, g);
        return false;
    }

    auto* mapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(g->device, transfer, false));
    std::memcpy(mapped,          verts, vbytes);
    std::memcpy(mapped + vbytes, idx,   ibytes);
    if (skin) std::memcpy(mapped + vbytes + ibytes, skin, sbytes);
    SDL_UnmapGPUTransferBuffer(g->device, transfer);

    SDL_GPUCommandBuffer *cmd  = SDL_AcquireGPUCommandBuffer(g->device);
    SDL_GPUCopyPass      *copy = SDL_BeginGPUCopyPass(cmd);

    SDL_GPUTransferBufferLocation src{ transfer, 0 };
    SDL_GPUBufferRegion           dst{ m->vertex_buffer, 0, vbytes };
    SDL_UploadToGPUBuffer(copy, &src, &dst, false);

    src.offset = vbytes;
    dst        = { m->index_buffer, 0, ibytes };
    SDL_UploadToGPUBuffer(copy, &src, &dst, false);

    if (skin) {
        src.offset = vbytes + ibytes;
        dst        = { m->skin_buffer, 0, sbytes };
        SDL_UploadToGPUBuffer(copy, &src, &dst, false);
    }

    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(g->device, transfer);

    m->index_count = icount;

    glm::vec3 lo(1e30f), hi(-1e30f);
    for (uint32_t i = 0; i < vcount; i++) { lo = glm::min(lo, verts[i].pos); hi = glm::max(hi, verts[i].pos); }
    m->center = (lo + hi) * 0.5f;
    m->radius = glm::length(hi - lo) * 0.5f;

    m->collision_positions.reserve(vcount);
    for (uint32_t i = 0; i < vcount; i++) m->collision_positions.push_back(verts[i].pos);
    m->collision_indices.assign(idx, idx + icount);
    return true;
}

    void mesh_destroy(Mesh* m, gpu::GPU* g) {
    if (m->vertex_buffer) SDL_ReleaseGPUBuffer(g->device, m->vertex_buffer);
    if (m->index_buffer)  SDL_ReleaseGPUBuffer(g->device, m->index_buffer);
    if (m->skin_buffer)   SDL_ReleaseGPUBuffer(g->device, m->skin_buffer);
    *m = {};
}

    void mesh_bind(SDL_GPURenderPass* pass, const Mesh* m, SDL_GPUBuffer* instances, uint32_t instance_offset_bytes, bool skinned) {
        SDL_GPUBufferBinding vbs[3] = { { m->vertex_buffer, 0 }, { instances, instance_offset_bytes }, { m->skin_buffer, 0 } };
        SDL_GPUBufferBinding ib{ m->index_buffer, 0 };
        SDL_BindGPUVertexBuffers(pass, 0, vbs, skinned ? 3 : 2);
        SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    }

    void mesh_draw_instanced(SDL_GPURenderPass* pass, const Mesh* m, uint32_t instance_count) {
        SDL_DrawGPUIndexedPrimitives(pass, m->index_count, instance_count, 0, 0, 0);
    }
}
