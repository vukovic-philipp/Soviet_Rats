#pragma once
// WLD-05: the places contracts play in. Each has its own land and a small operating base to work from.
#include <vector>

#include <glm/glm.hpp>

#include "state.hpp"

namespace rats {
    enum class Land : uint8_t { Meadow, Tundra, Steppe, Bureau, Count };   // Bureau: indoors, no land at all

    // Piles a digger can fill its bucket from.
    struct Heap { glm::vec3 pos; Kind kind; float scale; };

    // Where everything stands when a contract starts. All of it on levelled ground.
    struct Base {
        glm::vec3 cement, sand, gravel, rebar, tap, buckets;
        glm::vec3 mold_home[tune::MOLDS];
        glm::vec3 scrap, hut, office, trowels, spawn;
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
}
