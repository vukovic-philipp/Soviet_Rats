#pragma once
#include <cstdint>
#include <memory>
#include <vector>
#include <glm/vec4.hpp>
#include <spaghetti/animation.hpp>
#include "pipelines.hpp"

namespace spaghetti::model {
    // Material of the first usable primitive (one material per loaded mesh).
    struct MaterialData {
        glm::vec4 base_color{1.0f};
        float roughness = 0.6f;
        float metallic = 0.0f;
        uint8_t* image = nullptr;       // embedded base-color image file (png/jpg), owned
        uint32_t image_size = 0;
        char image_path[256] = {};      // else: external image path relative to the working dir
    };

    struct MeshData {
        pipelines::Vertex* verts;
        uint32_t vcount;
        uint32_t* idx;
        uint32_t icount;
        MaterialData material;
        std::vector<pipelines::SkinVertex> skin;      // one per vertex, empty for stiff models
        std::unique_ptr<anim::Skeleton> skeleton;
    };

    bool model_load(MeshData* out, const char* path);
    void model_free(MeshData* mesh);
}
