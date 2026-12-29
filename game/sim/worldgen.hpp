#pragma once
// WLD-08 .. WLD-12: worlds nobody drew. A pure function of land, seed and the size of the building, so host, guests
// and saves need nothing but the number of the contract. Where things stand is decided on a grid of whole numbers;
// only the shape of the ground in between is calculated with fractions.
#include <memory>

#include "terrain.hpp"

namespace rats {
    enum class Distance : uint8_t { Any, Near, Far, Across };      // Across: over the river, in the meadow

    // Rooms of the building, so that it leaves space for molds and stairs.
    std::shared_ptr<const World> make_world(Land land, uint32_t seed, int cols, int rows, Distance distance = Distance::Any);

    // Where the middle of a building of this size stands in the hand-made layout of a land's yard.
    glm::vec3 foundation_spot(Land layout, int cols, int rows);

    float world_height(const World& world, float x, float z);      // the shape itself, before it becomes a mesh
    std::vector<Placed> world_scenery(const World& world);

    // To the middle of a road; along = height of the road there.
    float road_distance(const Road& road, float x, float z, float* height = nullptr);
    bool on_a_road(const World& world, float x, float z, float margin);
}
