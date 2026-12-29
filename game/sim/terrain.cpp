#include "terrain.hpp"

#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "rules.hpp"
#include "worldgen.hpp"

namespace rats {
    using namespace tune;

    struct Ground {
        std::vector<float> heights;
        TerrainMesh mesh;
        std::vector<Placed> scenery;
        bool planted = false;
    };

    namespace {
        Ground& ground_of(const World& world) {
            if (!world.ground) world.ground = std::make_shared<Ground>();
            return *world.ground;
        }

        constexpr int CELLS = int(2.0f * WORLD_HALF / TERRAIN_CELL);

        float hash(int x, int z) {
            uint32_t h = uint32_t(x) * 374761393u + uint32_t(z) * 668265263u + 1337u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return float((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
        }
        float smooth(float lo, float hi, float v) {
            const float t = glm::clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }
        float noise(float x, float z) {
            const float fx = std::floor(x), fz = std::floor(z);
            const int ix = int(fx), iz = int(fz);
            const float u = smooth(0, 1, x - fx), v = smooth(0, 1, z - fz);
            return glm::mix(glm::mix(hash(ix, iz), hash(ix + 1, iz), u), glm::mix(hash(ix, iz + 1), hash(ix + 1, iz + 1), u), v);
        }
        float rect_distance(float x, float z, float x0, float x1, float z0, float z1) {
            const float dx = std::max({x0 - x, 0.0f, x - x1}), dz = std::max({z0 - z, 0.0f, z - z1});
            return std::sqrt(dx * dx + dz * dz);
        }

        // The shape of the meadow, sampled only at grid points.
        float meadow(float x, float z) {
            const float river = std::fabs(x - river_centre(z));
            float h = noise(x / 26.0f, z / 26.0f) * 5.5f + noise(x / 9.0f + 50.0f, z / 9.0f) * 1.3f;
            h = glm::mix(0.3f, h, smooth(9.0f, 30.0f, river));
            // the crag in the west: a long ramp up, then straight down
            const float side = 1.0f - smooth(12.0f, 24.0f, std::fabs(z + 20.0f));
            h += 8.0f * side * smooth(-34.0f, -58.0f, x) * (1.0f - smooth(-62.0f, -64.0f, x));
            // hills all around the edge
            h += 14.0f * smooth(78.0f, WORLD_HALF, std::max(std::fabs(x), std::fabs(z)));
            // levelled ground: the town, the dacha plot, the quarry floor
            h = glm::mix(1.0f, h, smooth(0.0f, 10.0f, rect_distance(x, z, -52.0f, 28.0f, -62.0f, -52.0f)));
            h = glm::mix(yard::DACHA.y, h, smooth(8.0f, 18.0f, glm::length(glm::vec2(x - yard::DACHA.x, z - yard::DACHA.z))));
            h = glm::mix(0.0f, h, smooth(10.0f, 15.0f, glm::length(glm::vec2(x - 74.0f, z - ROAD_Z))));
            // road and yard
            if (x > 0.0f) h = glm::mix(0.0f, h, std::max(smooth(3.0f, 9.0f, std::fabs(z - ROAD_Z)), smooth(74.0f, 82.0f, x)));
            // the dirt road climbs from the bridge to the dacha plot
            float along = 0.0f;
            const float off = site_road_distance(x, z, &along);
            h += (yard::DACHA.y * smooth(6.0f, 24.0f, along) - h) * (1.0f - smooth(4.5f, 9.0f, off));
            h *= smooth(0.0f, 24.0f, rect_distance(x, z, -19.0f, 16.0f, -18.0f, 18.0f));
            return glm::mix(-2.8f, h, smooth(3.0f, 11.0f, river));
        }

        // The other lands have no river, so they never reach down to the water level.
        float outpost(float x, float z) { return smooth(2.0f, 26.0f, rect_distance(x, z, -18.0f, 18.0f, -18.0f, 18.0f)); }

        float tundra(float x, float z) {      // long drifts, a frozen lake, white mountains at the edge
            float h = noise(x / 30.0f + 7.0f, z / 22.0f) * 5.0f + noise(x / 8.0f + 90.0f, z / 13.0f) * 0.9f;
            const float edge = std::max(std::fabs(x), std::fabs(z));
            h += 18.0f * smooth(70.0f, WORLD_HALF, edge) * (0.6f + 0.8f * noise(x / 12.0f, z / 12.0f + 30.0f));
            h = glm::mix(0.3f, h, smooth(LAKE_RADIUS - 1.0f, LAKE_RADIUS + 12.0f, glm::distance(glm::vec2(x, z), FROZEN_LAKE)));
            return h * outpost(x, z);
        }

        float steppe(float x, float z) {      // almost flat, with table mountains
            const float n = noise(x / 27.0f + 20.0f, z / 27.0f + 3.0f);
            float h = noise(x / 40.0f, z / 40.0f + 11.0f) * 2.2f + noise(x / 7.0f + 5.0f, z / 7.0f) * 0.35f;
            h += 7.0f * smooth(0.60f, 0.67f, n) + 5.0f * smooth(0.76f, 0.82f, n);
            h += 9.0f * smooth(84.0f, 92.0f, std::max(std::fabs(x), std::fabs(z)));
            return h * outpost(x, z);
        }

        const std::vector<float>& grid(const World& world) {
            Ground& ground = ground_of(world);
            if (ground.heights.empty()) {
                const bool classic = world.seed == 0;
                float (*const shape)(float, float) = world.land == Land::Tundra ? tundra : world.land == Land::Steppe ? steppe : meadow;
                ground.heights.resize(size_t((CELLS + 1) * (CELLS + 1)));
                for (int j = 0; j <= CELLS; j++)
                    for (int i = 0; i <= CELLS; i++) {
                        const float x = float(i) * TERRAIN_CELL - WORLD_HALF, z = float(j) * TERRAIN_CELL - WORLD_HALF;
                        ground.heights[size_t(j * (CELLS + 1) + i)] = classic ? shape(x, z) : world_height(world, x, z);
                    }
            }
            return ground.heights;
        }
        float grid_at(const std::vector<float>& grid, int i, int j) { return grid[size_t(j * (CELLS + 1) + i)]; }
    }

    float river_centre(const World& world, float z) {
        const River& r = world.flow;
        return r.middle + r.wide * std::sin(z * 0.06f + r.phase_wide) + r.narrow * std::sin(z * 0.13f + r.phase_narrow);
    }
    float river_centre(float z) { return 40.0f + 7.0f * std::sin(z * 0.06f) + 3.0f * std::sin(z * 0.13f); }

    glm::vec3 bridge_centre() { return {std::round(river_centre(ROAD_Z)), 0.0f, ROAD_Z}; }

    const std::vector<glm::vec2>& site_road() {
        static const std::vector<glm::vec2> points = [] {
            std::vector<glm::vec2> p{{61, ROAD_Z}, {65, 11}, {68.5f, 8}, {70, 3}, {69, -2}, {66, -6}, {64, -9}};
            for (int round = 0; round < 2; round++) {        // cut the corners into a curve
                std::vector<glm::vec2> q{p.front()};
                for (size_t i = 0; i + 1 < p.size(); i++) {
                    q.push_back(glm::mix(p[i], p[i + 1], 0.25f));
                    q.push_back(glm::mix(p[i], p[i + 1], 0.75f));
                }
                q.push_back(p.back());
                p = q;
            }
            return p;
        }();
        return points;
    }

    float site_road_distance(float x, float z, float* along) {
        const std::vector<glm::vec2>& road = site_road();
        const glm::vec2 p(x, z);
        float best = 1e9f, walked = 0.0f;
        for (size_t i = 0; i + 1 < road.size(); i++) {
            const glm::vec2 d = road[i + 1] - road[i];
            const float t = glm::clamp(glm::dot(p - road[i], d) / glm::dot(d, d), 0.0f, 1.0f);
            const float away = glm::distance(p, road[i] + d * t);
            if (away < best) {
                best = away;
                if (along) *along = walked + glm::length(d) * t;
            }
            walked += glm::length(d);
        }
        return best;
    }

    float ground_height(const World& world, float x, float z) {
        if (world.land == Land::Bureau) return 0.0f;
        const std::vector<float>& g = grid(world);
        const float gx = glm::clamp((x + WORLD_HALF) / TERRAIN_CELL, 0.0f, float(CELLS) - 0.001f);
        const float gz = glm::clamp((z + WORLD_HALF) / TERRAIN_CELL, 0.0f, float(CELLS) - 0.001f);
        const int i = int(gx), j = int(gz);
        const float u = gx - float(i), v = gz - float(j);
        const float h10 = grid_at(g, i + 1, j), h01 = grid_at(g, i, j + 1);
        if (u + v <= 1.0f) {
            const float h00 = grid_at(g, i, j);
            return h00 + u * (h10 - h00) + v * (h01 - h00);
        }
        const float h11 = grid_at(g, i + 1, j + 1);
        return h11 + (1.0f - u) * (h01 - h11) + (1.0f - v) * (h10 - h11);
    }

    glm::vec3 on_ground(const World& world, float x, float z) { return {x, ground_height(world, x, z), z}; }

    const TerrainMesh& terrain_mesh(const World& world) {
        TerrainMesh& m = ground_of(world).mesh;
        if (!m.verts.empty()) return m;
        const std::vector<float>& g = grid(world);
        m.verts.reserve(size_t(CELLS * CELLS * 6));
        const auto at = [&g](int i, int j) {
            return glm::vec3(float(i) * TERRAIN_CELL - WORLD_HALF, grid_at(g, i, j), float(j) * TERRAIN_CELL - WORLD_HALF);
        };
        for (int j = 0; j < CELLS; j++)
            for (int i = 0; i < CELLS; i++) {
                for (const glm::vec3& v : {at(i, j), at(i, j + 1), at(i + 1, j)}) m.verts.push_back(v);
                for (const glm::vec3& v : {at(i + 1, j), at(i, j + 1), at(i + 1, j + 1)}) m.verts.push_back(v);
            }
        return m;
    }

    const char* decor_model(Decor d) {
        static const char* const names[] = {"pine", "birch", "bush", "rock", "grass", "block", "fence", "banner",
                                            "pine_snow", "snowdrift", "saxaul", "hay",
                                            "city_tower", "city_shop", "city_kiosk", "street_lamp", "bench", "snag", "reeds", "peat_stack", "parking_sign", "parking_bay", "city_block"};
        return names[int(d)];
    }
    bool decor_solid(Decor d) { return d != Decor::Bush && d != Decor::Grass && d != Decor::Hay && d != Decor::Reeds && d != Decor::ParkingBay; }
    glm::quat decor_rotation(const Placed& p) {
        return glm::angleAxis(p.yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(p.tilt, glm::vec3(0, 0, 1));
    }

    namespace {
        constexpr float QUARTER = glm::half_pi<float>();

        void add_fence(std::vector<Placed>* out, Land land, float x, float z, bool along_z) {
            // from post to post, so neighbouring sections meet on a slope
            const glm::vec3 a = along_z ? on_ground(land, x, z + 1.25f) : on_ground(land, x - 1.25f, z);
            const glm::vec3 b = along_z ? on_ground(land, x, z - 1.25f) : on_ground(land, x + 1.25f, z);
            out->push_back({Decor::Fence, (a + b) * 0.5f, along_z ? QUARTER : 0.0f, 1.0f, std::atan2(b.y - a.y, 2.5f)});
        }

        std::vector<Placed> meadow_scenery() {
            std::vector<Placed> out;
            const float H = YARD_HALF;
            // the fence follows the ground; gates: road (east), forest (west), south
            for (float t = -H + 1.25f; t < H; t += 2.5f) {
                add_fence(&out, Land::Meadow, t, -H, false);
                if (std::fabs(t) > 3.5f) {
                    add_fence(&out, Land::Meadow, t, H, false);
                    add_fence(&out, Land::Meadow, -H, t, true);
                }
                if (std::fabs(t - ROAD_Z) > 4.5f) add_fence(&out, Land::Meadow, H, t, true);
            }
            for (float x : {-18.0f, -6.0f, 6.0f, 18.0f}) out.push_back({Decor::Banner, on_ground(Land::Meadow, x, -H + 1.0f)});
            out.push_back({Decor::Banner, on_ground(Land::Meadow, -59.0f, -20.0f)});
            for (int i = 0; i < 5; i++)
                out.push_back({Decor::Block, on_ground(Land::Meadow, -44.0f + 16.0f * float(i), -57.0f) - glm::vec3(0, 0.1f, 0), glm::pi<float>()});

            const size_t fixed = out.size();
            int salt = 0;
            for (int n = 0; n < 1500 && out.size() < fixed + 420; n++) {
                const float x = (hash(n, 1) * 2.0f - 1.0f) * (WORLD_HALF - 6.0f);
                const float z = (hash(n, 2) * 2.0f - 1.0f) * (WORLD_HALF - 6.0f);
                if (rect_distance(x, z, -H - 2, H + 2, -H - 2, H + 2) <= 0.0f) continue;
                if (std::fabs(x - river_centre(z)) < 9.0f || (x > 0 && std::fabs(z - ROAD_Z) < 6.0f)) continue;
                if (glm::length(glm::vec2(x - 74.0f, z - ROAD_Z)) < 13.0f) continue;
                if (glm::length(glm::vec2(x - yard::DACHA.x, z - yard::DACHA.z)) < 11.0f) continue;
                if (site_road_distance(x, z) < 6.0f) continue;
                if (rect_distance(x, z, -54.0f, 30.0f, -64.0f, -50.0f) <= 0.0f) continue;
                const float pick = hash(n, 3);
                const Decor kind = pick < 0.34f ? Decor::Pine : pick < 0.52f ? Decor::Birch : pick < 0.68f ? Decor::Bush
                                 : pick < 0.77f ? Decor::Rock : Decor::Grass;
                const bool big = kind == Decor::Pine || kind == Decor::Birch;
                bool crowded = false;
                for (size_t k = fixed; k < out.size() && !crowded; k++)
                    crowded = glm::length(glm::vec2(out[k].pos.x - x, out[k].pos.z - z)) < (big ? 3.2f : 1.8f);
                if (crowded) continue;
                out.push_back({kind, on_ground(Land::Meadow, x, z) - glm::vec3(0, 0.05f, 0), hash(n, 4) * glm::two_pi<float>(),
                               0.75f + 0.6f * hash(n, 5 + salt)});
            }
            return out;
        }

        // A fenced square with a gate on every side, and whatever grows out there.
        std::vector<Placed> outpost_scenery(Land land) {
            std::vector<Placed> out;
            const float H = land_info(land).fence;
            for (float t = -H + 1.25f; t < H; t += 2.5f)
                for (float side : {-H, H})
                    if (std::fabs(t) > 3.5f) {
                        add_fence(&out, land, t, side, false);
                        add_fence(&out, land, side, t, true);
                    }
            for (float x : {-5.0f, 5.0f})
                for (float side : {-1.0f, 1.0f}) out.push_back({Decor::Banner, on_ground(land, x, side * (H - 1.0f))});

            const bool snow = land == Land::Tundra;
            const int seed = snow ? 1000 : 2000;
            const size_t fixed = out.size();
            for (int n = 0; n < 1400 && out.size() < fixed + (snow ? 330 : 300); n++) {
                const float x = (hash(n, seed + 1) * 2.0f - 1.0f) * (WORLD_HALF - 6.0f), z = (hash(n, seed + 2) * 2.0f - 1.0f) * (WORLD_HALF - 6.0f);
                if (rect_distance(x, z, -H - 2, H + 2, -H - 2, H + 2) <= 0.0f) continue;
                if (snow && glm::distance(glm::vec2(x, z), FROZEN_LAKE) < LAKE_RADIUS + 2.0f) continue;
                const float pick = hash(n, seed + 3);
                const Decor kind = snow ? (pick < 0.55f ? Decor::SnowPine : pick < 0.72f ? Decor::Rock : Decor::Drift)
                                        : (pick < 0.16f ? Decor::Saxaul : pick < 0.32f ? Decor::Rock : Decor::Hay);
                const bool big = kind == Decor::SnowPine || kind == Decor::Saxaul;
                bool crowded = false;
                for (size_t k = fixed; k < out.size() && !crowded; k++)
                    crowded = glm::length(glm::vec2(out[k].pos.x - x, out[k].pos.z - z)) < (big ? 3.2f : 2.0f);
                if (crowded) continue;
                out.push_back({kind, on_ground(land, x, z) - glm::vec3(0, 0.05f, 0), hash(n, seed + 4) * glm::two_pi<float>(), 0.75f + 0.7f * hash(n, seed + 5)});
            }
            return out;
        }
    }

    const std::vector<Placed>& scenery(const World& world) {
        Ground& ground = ground_of(world);
        if (!ground.planted) {
            ground.planted = true;
            if (world.seed) ground.scenery = world_scenery(world);
            else if (world.land == Land::Meadow) ground.scenery = meadow_scenery();
            else if (world.land != Land::Bureau) ground.scenery = outpost_scenery(world.land);
        }
        return ground.scenery;
    }
}
