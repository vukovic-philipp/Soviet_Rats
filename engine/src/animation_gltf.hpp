#pragma once
#include <cgltf.h>
#include <spaghetti/animation.hpp>

namespace spaghetti::anim {
    // Skeleton of a skin with the file's animations. remap[i]: our index of the skin's joint i (ours has parents first).
    bool skeleton_from_gltf(const cgltf_data* data, const cgltf_skin* skin, Skeleton* out, std::vector<uint8_t>* remap);
}
