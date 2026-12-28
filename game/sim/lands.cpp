#include "lands.hpp"

#include <glm/gtc/constants.hpp>

#include "rules.hpp"

namespace rats {
    namespace {
        constexpr float EAST = glm::half_pi<float>(), WEST = -EAST, SOUTH = glm::pi<float>();

        std::vector<LandInfo> make_lands() {
            LandInfo meadow{"Onion Meadows", true, tune::YARD_HALF, {}};
            Base& m = meadow.base;
            m.cement = yard::CEMENT;
            m.sand = yard::SAND;
            m.gravel = yard::GRAVEL;
            m.rebar = yard::REBAR;
            m.tap = yard::TAP;
            m.buckets = yard::BUCKETS;
            m.scrap = yard::SCRAP;
            m.hut = yard::HUT;
            m.office = {-5.5f, 0.0f, 15.5f};
            m.trowels = yard::TROWELS;
            m.spawn = yard::SPAWN;
            for (int i = 0; i < tune::MOLDS; i++) m.mold_home[i] = yard::MOLD_HOME[i];
            for (int i = 0; i < tune::VEHICLES; i++) { m.parking[i] = yard::PARKING[i]; m.parking_yaw[i] = yard::PARKING_YAW; }
            m.plots = {yard::DACHA};
            m.heaps = {{yard::SAND, Kind::Sand, 1.0f}, {yard::GRAVEL, Kind::Gravel, 1.0f},
                       {{78.0f, 0.0f, 6.0f}, Kind::Sand, QUARRY_HEAP}, {{78.0f, 0.0f, 18.0f}, Kind::Gravel, QUARRY_HEAP}};

            // building in the west, supplies in the east
            LandInfo tundra{"The Far North", false, tune::OUTPOST_HALF, {}};
            Base& t = tundra.base;
            t.cement = {13, 0, -5.5f};
            t.sand = {14, 0, 0};
            t.gravel = {13, 0, 5.5f};
            t.rebar = {7.5f, 0, -7.5f};
            t.tap = {9.5f, 0, 8};
            t.buckets = {6.5f, 0, 6};
            t.mold_home[0] = {1.5f, 0, -4.6f};
            t.mold_home[1] = {1.5f, 0, 4.6f};
            t.mold_home[2] = {1.5f, 0, -9.0f};
            t.mold_home[3] = {-7.0f, 0, 8.0f};
            t.scrap = {-2.5f, 0, 11.5f};
            t.hut = {13, 0, 13};
            t.office = {5.5f, 0, 15.5f};
            t.trowels = {-3.5f, 0, 5};
            t.spawn = {4, 0.5f, 10.5f};
            const glm::vec3 tp[tune::VEHICLES] = {{-8, 0, -9.5f}, {8, 0, 0}, {8, 0, -14}, {-1.5f, 0, -14.5f}};
            for (int i = 0; i < tune::VEHICLES; i++) { t.parking[i] = tp[i]; t.parking_yaw[i] = WEST; }
            t.heaps = {{t.sand, Kind::Sand, 1.0f}, {t.gravel, Kind::Gravel, 1.0f}};

            // supplies in the north, building in the south
            LandInfo steppe{"The Dry Steppe", false, tune::OUTPOST_HALF, {}};
            Base& s = steppe.base;
            s.cement = {-5.5f, 0, -13};
            s.sand = {0, 0, -14};
            s.gravel = {5.5f, 0, -13};
            s.rebar = {-9.5f, 0, -8};
            s.tap = {9, 0, -8.5f};
            s.buckets = {5.5f, 0, -6.5f};
            s.mold_home[0] = {-3.6f, 0, -1.5f};
            s.mold_home[1] = {3.9f, 0, -1.5f};
            s.mold_home[2] = {-9.0f, 0, -1.5f};
            s.mold_home[3] = {9.0f, 0, -1.5f};
            s.scrap = {-13.5f, 0, 3.0f};
            s.hut = {14, 0, 4};
            s.office = {14, 0, 9};
            s.trowels = {-7, 0, 5};
            s.spawn = {9, 0.5f, 4};
            const glm::vec3 sp[tune::VEHICLES] = {{-11, 0, 13}, {0, 0, -8}, {14, 0, -14}, {2, 0, 15}};
            const float sy[tune::VEHICLES] = {EAST, SOUTH, WEST, EAST};
            for (int i = 0; i < tune::VEHICLES; i++) { s.parking[i] = sp[i]; s.parking_yaw[i] = sy[i]; }
            s.heaps = {{s.sand, Kind::Sand, 1.0f}, {s.gravel, Kind::Gravel, 1.0f}};

            LandInfo bureau{"The Bureau", false, 0.0f, {}};
            bureau.base = meadow.base;            // only the spawn is used
            bureau.base.heaps.clear();
            bureau.base.spawn = {1.2f, 0.5f, 0.35f};
            return {meadow, tundra, steppe, bureau};
        }
    }

    const LandInfo& land_info(Land l) {
        static const std::vector<LandInfo> lands = make_lands();
        return lands[size_t(l) < lands.size() ? size_t(l) : 0];
    }
}
