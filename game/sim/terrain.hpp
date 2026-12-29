#pragma once
// The land around the yard (WLD requirements): one height function everything agrees on, plus the
// fixed list of things that stand on it. Deterministic, so host and clients build the same world.
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "lands.hpp"

namespace rats {
    constexpr float TERRAIN_CELL = 2.0f;

    float ground_height(const World& world, float x, float z);   // exactly the surface of the collision mesh
    glm::vec3 on_ground(const World& world, float x, float z);
    float river_centre(const World& world, float z);             // x of the middle of the river
    // the same for the maps drawn by hand
    inline float ground_height(Land land, float x, float z) { return ground_height(classic_world(land), x, z); }
    inline glm::vec3 on_ground(Land land, float x, float z) { return on_ground(classic_world(land), x, z); }
    float river_centre(float z);

    struct TerrainMesh {
        std::vector<glm::vec3> verts;               // three per triangle
    };
    const TerrainMesh& terrain_mesh(const World& world);

    enum class Decor : uint8_t { Pine, Birch, Bush, Rock, Grass, Block, Fence, Banner, SnowPine, Drift, Saxaul, Hay,
                                 Tower, Shop, Kiosk, Lamp, Bench, Snag, Reeds, PeatStack, ParkingSign, ParkingBay, House };
    struct Placed {
        Decor kind;
        glm::vec3 pos;
        float yaw = 0.0f;
        float scale = 1.0f;
        float tilt = 0.0f;                          // about the local Z axis: fences follow the slope
    };
    const std::vector<Placed>& scenery(const World& world);
    inline const std::vector<Placed>& scenery(Land land) { return scenery(classic_world(land)); }
    const char* decor_model(Decor d);
    bool decor_solid(Decor d);
    glm::quat decor_rotation(const Placed& p);
    inline const glm::vec2 FROZEN_LAKE{52.0f, 40.0f};   // tundra
    constexpr float LAKE_RADIUS = 16.0f;
    constexpr float QUARRY_HEAP = 2.0f;             // scale of the heaps in the quarry

    // The road from the east gate over the river to the quarry runs along this z.
    constexpr float ROAD_Z = 12.0f;
    constexpr float BRIDGE_HALF = 14.0f, BRIDGE_WIDTH = 3.0f, BRIDGE_TOP = 0.12f;
    glm::vec3 bridge_centre();

    // WLD-04: the dirt road that leaves it behind the bridge and leads to the dacha plot.
    constexpr float SITE_ROAD_HALF = 3.2f;
    const std::vector<glm::vec2>& site_road();      // corner points (x, z), from the bridge to the plot
    float site_road_distance(float x, float z, float* along = nullptr);   // to its middle; along = metres from the bridge
}
