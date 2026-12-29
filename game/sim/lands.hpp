#pragma once
// WLD-05: the places contracts play in. Each has its own land and a small operating base to work from.
#include <memory>
#include <vector>

#include <glm/glm.hpp>

#include "state.hpp"

namespace rats {
    enum class Land : uint8_t { Meadow, Tundra, Steppe, City, Bog, Bureau, Count };   // City and Bog have no map drawn by hand. Bureau: indoors, no land at all

    // Piles a digger can fill its bucket from.
    struct Heap { glm::vec3 pos; Kind kind; float scale; };

    // Where everything stands when a contract starts. All of it on levelled ground.
    struct Base {
        glm::vec3 cement, sand, gravel, rebar, tap;
        glm::vec3 mold_home[tune::MOLDS];
        glm::vec3 scrap, office, spawn;     // office: the container of the bureau from outside
        glm::vec3 shed;                     // the container, with the tool rack. The same as `office`, unless the site is away: then `office` is only the middle of the parking lot's south side (WLD-10)
        glm::vec3 parking[tune::VEHICLES];
        float parking_yaw[tune::VEHICLES];
        std::vector<glm::vec3> plots;       // building plots with a foundation of their own, used or not
        std::vector<Heap> heaps;
    };

    struct LandInfo {
        const char* name;
        bool river;                         // river, bridge and roads: the meadow
        float fence;                        // half the side of the fenced square
        Base base;
    };

    const LandInfo& land_info(Land l);

    // --- worlds -----------------------------------------------------------------------------------
    // WLD-08: a piece of a land. Seed 0 is the map of the land drawn by hand; every other one is made by worldgen.cpp.
    struct Fenced {                         // a levelled square with a fence around it
        glm::vec3 middle{0.0f};
        float half = 0.0f;
        std::vector<glm::vec2> gates;       // on the fence, relative to the middle
    };
    struct Road {
        std::vector<glm::vec2> line;        // corner points (x, z)
        std::vector<float> height;          // of the ground at each of them
        float half = 0.0f;                  // of its width
    };
    struct River { float middle = 0.0f, wide = 0.0f, narrow = 0.0f, phase_wide = 0.0f, phase_narrow = 0.0f; };   // runs along z
    struct Lake { glm::vec2 at{0.0f}; float radius = 0.0f; };       // frozen

    struct Ground;                          // heights, mesh and scenery, made when somebody asks for them (terrain.cpp)
    struct World {
        Land land = Land::Meadow;
        uint32_t seed = 0;
        Base base;
        glm::vec3 site{0.0f};               // middle of the foundation of a generated world
        bool away = false;                  // WLD-10: the site has a yard of its own, the one with the container is a parking lot
        bool across = false;                // and it is on the other side of the river
        std::vector<Fenced> yards;          // generated: the one with the container, then the site if it is away
        std::vector<Road> roads;            // generated; when the site is away the first one leads there
        bool river = false, pools = false;  // is there water, and what kind
        River flow;
        glm::vec3 bridge{0.0f};             // with a river
        Lake lake;
        glm::vec3 hill{0.0f};               // generated: a landmark, y is its height, 0 = none
        float hills = 0.0f, grain = 1.0f;   // generated: height and size of the ordinary ones
        glm::vec3 quarry{0.0f};
        bool has_quarry = false;
        mutable std::shared_ptr<Ground> ground;
    };
    const World& classic_world(Land l);     // the one drawn by hand
}
