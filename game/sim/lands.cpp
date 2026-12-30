#include "lands.hpp"

#include <glm/gtc/constants.hpp>

#include "rules.hpp"

namespace rats {
    namespace {
        constexpr float WEST = -glm::half_pi<float>();

        std::vector<LandInfo> make_lands() {
            LandInfo meadow{"Onion Meadows", true, tune::YARD_HALF, {}};
            Base& m = meadow.base;
            m.cement = yard::CEMENT;
            m.sand = yard::SAND;
            m.gravel = yard::GRAVEL;
            m.rebar = yard::REBAR;
            m.tap = yard::TAP;
            m.scrap = yard::SCRAP;
            m.office = {-5.5f, 0.0f, 15.5f};
            m.spawn = yard::SPAWN;
            for (int i = 0; i < tune::MOLDS; i++) m.mold_home[i] = yard::MOLD_HOME[i];
            for (int i = 0; i < tune::VEHICLES; i++) { m.parking[i] = yard::PARKING[i]; m.parking_yaw[i] = yard::PARKING_YAW; }
            m.mixer = {-8.0f, 0.0f, -0.6f};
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
            t.mold_home[0] = {1.5f, 0, -4.6f};
            t.mold_home[1] = {1.5f, 0, 4.6f};
            t.mold_home[2] = {1.5f, 0, -9.0f};
            t.mold_home[3] = {-7.0f, 0, 8.0f};
            t.scrap = {-2.5f, 0, 11.5f};
            t.office = {5.5f, 0, 15.5f};
            t.spawn = {4, 0.5f, 10.5f};
            const glm::vec3 tp[tune::VEHICLES] = {{14.2f, 0, 14.6f}, {10.7f, 0, 14.0f}, {1.4f, 0, 15.6f}, {-6.2f, 0, 14.4f}, {17.9f, 0, 14.6f}, {-10.6f, 0, 14.4f}};
            for (int i = 0; i < tune::VEHICLES; i++) { t.parking[i] = tp[i]; t.parking_yaw[i] = 0.0f; }
            t.mixer = {8.0f, 0.0f, -0.6f};
            t.heaps = {{t.sand, Kind::Sand, 1.0f}, {t.gravel, Kind::Gravel, 1.0f}};

            // supplies in the north, building in the south
            LandInfo steppe{"The Dry Steppe", false, tune::OUTPOST_HALF, {}};
            Base& s = steppe.base;
            s.cement = {-5.5f, 0, -13};
            s.sand = {0, 0, -14};
            s.gravel = {5.5f, 0, -13};
            s.rebar = {-9.5f, 0, -8};
            s.tap = {9, 0, -8.5f};
            s.tap_yaw = glm::pi<float>();
            s.mold_home[0] = {-3.6f, 0, -1.5f};
            s.mold_home[1] = {3.9f, 0, -1.5f};
            s.mold_home[2] = {-9.0f, 0, -1.5f};
            s.mold_home[3] = {9.0f, 0, -1.5f};
            s.scrap = {-13.5f, 0, 3.0f};
            s.office = {14, 0, 9};
            s.spawn = {9, 0.5f, 4};
            const glm::vec3 sp[tune::VEHICLES] = {{15, 0, 2.2f}, {14.4f, 0, 12.7f}, {15.5f, 0, -1.2f}, {14.6f, 0, 16.3f}, {14.6f, 0, 20.1f}, {15.5f, 0, -5.2f}};
            for (int i = 0; i < tune::VEHICLES; i++) { s.parking[i] = sp[i]; s.parking_yaw[i] = WEST; }
            s.mixer = {0.0f, 0.0f, -8.0f};
            s.heaps = {{s.sand, Kind::Sand, 1.0f}, {s.gravel, Kind::Gravel, 1.0f}};

            LandInfo bureau{"The Bureau", false, 0.0f, {}};
            bureau.base = meadow.base;            // only the spawn is used
            bureau.base.heaps.clear();
            bureau.base.spawn = {1.2f, 0.5f, 0.35f};
            // WLD-11, WLD-12: these two only exist as generated worlds, which bring a base of their own
            LandInfo city{"Onion City", false, tune::YARD_HALF, meadow.base}, bog{"The Great Onion Bog", false, tune::YARD_HALF, meadow.base};
            return {meadow, tundra, steppe, city, bog, bureau};
        }
    }

    const LandInfo& land_info(Land l) {
        static const std::vector<LandInfo> lands = make_lands();
        return lands[size_t(l) < lands.size() ? size_t(l) : 0];
    }

    const World& classic_world(Land l) {
        static const std::vector<World> worlds = [] {
            std::vector<World> out;
            for (int i = 0; i < int(Land::Count); i++) {
                World w;
                w.land = Land(i);
                w.base = land_info(w.land).base;
                w.river = land_info(w.land).river;
                if (w.river) {
                    w.flow = {40.0f, 7.0f, 3.0f, 0.0f, 0.0f};
                    w.bridge = bridge_centre();
                }
                if (w.land == Land::Tundra) w.lake = {FROZEN_LAKE, LAKE_RADIUS};
                out.push_back(std::move(w));
            }
            return out;
        }();
        return worlds[size_t(l) < worlds.size() ? size_t(l) : 0];
    }
}
