// WLD-08 .. WLD-12: worlds from a number. First a plan in whole metres (river, yards, quarry, roads), found by throwing
// dice until everything fits; then the shape of the ground around it; then what grows on it.
// What a seed stands for must not change: saved sites depend on it (pinned in sim_test).
#include "worldgen.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <queue>

#include <glm/gtc/constants.hpp>

#include "dice.hpp"
#include "rules.hpp"

namespace rats {
    using namespace tune;

    namespace {
        constexpr int KNOT = 8;                     // metres between the points roads can lead through
        constexpr int KNOTS = 9;                    // of them from the middle of the world to each side
        constexpr int YARD = int(YARD_HALF), LOT = int(LOT_HALF);
        constexpr int QUARRY_RADIUS = 17, HILL_RADIUS = 24, BANK = 14;       // BANK: from the middle of the river to dry land
        constexpr int APART = 16;                   // between two fences: the ground needs room to get from one height to the other
        constexpr int ATTEMPTS = 2000;
        constexpr float STEEPEST = 0.14f;           // of a road
        constexpr float GATE_HALF = 4.5f;

        // --- small tools ----------------------------------------------------------------------------
        float hash(uint32_t seed, int x, int z) {
            uint32_t h = uint32_t(x) * 374761393u + uint32_t(z) * 668265263u + seed * 2246822519u + 1337u;
            h = (h ^ (h >> 13)) * 1274126177u;
            return float((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
        }
        float smooth(float lo, float hi, float v) {
            const float t = glm::clamp((v - lo) / (hi - lo), 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        }
        float noise(uint32_t seed, float x, float z) {
            const float fx = std::floor(x), fz = std::floor(z);
            const int ix = int(fx), iz = int(fz);
            const float u = smooth(0, 1, x - fx), v = smooth(0, 1, z - fz);
            return glm::mix(glm::mix(hash(seed, ix, iz), hash(seed, ix + 1, iz), u), glm::mix(hash(seed, ix, iz + 1), hash(seed, ix + 1, iz + 1), u), v);
        }
        float outside(const Fenced& yard, float x, float z) {      // distance to its fence, 0 within
            const float dx = std::max(0.0f, std::fabs(x - yard.middle.x) - yard.half), dz = std::max(0.0f, std::fabs(z - yard.middle.z) - yard.half);
            return std::sqrt(dx * dx + dz * dz);
        }

        // --- the plan -------------------------------------------------------------------------------
        struct Point { int x = 0, z = 0; bool operator==(const Point&) const = default; };
        constexpr Point WAY[8] = {{0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}};   // clockwise from the north
        struct Gate { Point at; int way; };         // relative to the middle of its yard; way: out of it

        // Gates behind which a vehicle finds room in the layouts of lands.cpp and on the parking lot.
        std::vector<Gate> gates_of(Land layout) {
            const Gate north{{0, -YARD}, 0}, east{{YARD, 0}, 2}, south{{0, YARD}, 4}, west{{-YARD, 0}, 6};
            if (layout == Land::Tundra) return {north, west};
            if (layout == Land::Steppe) return {south, west};
            return {north, east};
        }
        std::vector<Gate> gates_of_lot() { return {{{0, -LOT}, 0}, {{LOT, -8}, 2}, {{-LOT, -8}, 6}}; }

        int apart(Point a, Point b) { return std::max(std::abs(a.x - b.x), std::abs(a.z - b.z)); }

        struct Plan {
            Point home, site, quarry, lake, hill, bridge;
            int home_half = YARD, lake_radius = 0;
            bool away = false, has_quarry = false, has_hill = false, river = false;
            int river_low = 0, river_high = 0;      // the middle of the river stays between them
            std::vector<std::vector<Point>> roads;

            bool dry(Point p, int radius) const { return !river || p.x + radius + BANK <= river_low || p.x - radius - BANK >= river_high; }
            bool east_of_river(Point p) const { return p.x > river_high; }
            // Is there room for something round (or square) besides the yards and the quarry?
            bool free(Point p, int radius) const {
                return dry(p, radius) && apart(p, home) >= radius + home_half + 6 && !(away && apart(p, site) < radius + YARD + 6)
                    && !(has_quarry && apart(p, quarry) < radius + QUARRY_RADIUS + 4) && !(lake_radius && apart(p, lake) < radius + lake_radius + 4);
            }
        };

        Point throw_point(Dice& dice, int limit) {              // on the knots, at most `limit` metres from the middle of the world
            const int n = limit / KNOT;
            const int x = dice.roll(2 * n + 1) - n, z = dice.roll(2 * n + 1) - n;
            return {x * KNOT, z * KNOT};
        }

        // Shortest way over the knots that never turns by more than 45 degrees at once, so that every vehicle can follow it.
        class Pathfinder {
        public:
            Pathfinder(const World& world, const Plan& plan, uint32_t seed) {
                for (int j = 0; j < SIDE; j++)
                    for (int i = 0; i < SIDE; i++) {
                        const Point p{(i - KNOTS) * KNOT, (j - KNOTS) * KNOT};
                        const auto in = [&](Point yard, int half) { return apart(p, yard) < half + KNOT; };
                        bool closed = in(plan.home, plan.home_half) || (plan.away && in(plan.site, YARD));
                        closed = closed || (plan.river && std::fabs(float(p.x) - river_centre(world, float(p.z))) < float(BANK) + 1.0f);
                        closed = closed || (plan.lake_radius && apart(p, plan.lake) < plan.lake_radius + KNOT) || (plan.has_hill && apart(p, plan.hill) < HILL_RADIUS - KNOT);
                        closed_[index(p)] = closed;
                        price_[index(p)] = int(scramble(seed ^ uint32_t(j * SIDE + i) * 7919u) % 14u);          // roads wind
                    }
            }

            // From `from`, leaving it in direction `out`, to `to`, arriving in direction `in`. Empty: there is none.
            std::vector<Point> way(Point from, int out, Point to, int in) const {
                std::array<int, STATES> cost, before;
                cost.fill(1 << 30);
                before.fill(-1);
                using Entry = std::pair<int, int>;
                std::priority_queue<Entry, std::vector<Entry>, std::greater<>> open;
                const int start = index(from) * 8 + out;
                cost[size_t(start)] = 0;
                open.push({0, start});
                while (!open.empty()) {
                    const auto [so_far, state] = open.top();
                    open.pop();
                    if (so_far > cost[size_t(state)]) continue;
                    const Point p = point(state / 8);
                    const int heading = state % 8;
                    if (p == to && heading == in) {
                        std::vector<Point> path;
                        for (int s = state; s >= 0; s = before[size_t(s)]) path.push_back(point(s / 8));
                        std::reverse(path.begin(), path.end());
                        return path;
                    }
                    for (const int turn : {0, 1, 7}) {
                        if (state == start && turn) continue;
                        const int next_way = (heading + turn) % 8;
                        const Point q{p.x + WAY[next_way].x * KNOT, p.z + WAY[next_way].z * KNOT};
                        if (std::abs(q.x) > KNOTS * KNOT || std::abs(q.z) > KNOTS * KNOT) continue;
                        if (q == to ? next_way != in : bool(closed_[index(q)])) continue;
                        const int next = int(index(q)) * 8 + next_way, total = so_far + (next_way % 2 ? 14 : 10) + price_[index(q)] + (turn ? 4 : 0);
                        if (total >= cost[size_t(next)]) continue;
                        cost[size_t(next)] = total;
                        before[size_t(next)] = state;
                        open.push({total, next});
                    }
                }
                return {};
            }

        private:
            static constexpr int SIDE = 2 * KNOTS + 1, STATES = SIDE * SIDE * 8;
            static size_t index(Point p) { return size_t((p.z / KNOT + KNOTS) * SIDE + p.x / KNOT + KNOTS); }
            static Point point(int i) { return {(i % SIDE - KNOTS) * KNOT, (i / SIDE - KNOTS) * KNOT}; }
            bool closed_[SIDE * SIDE] = {};
            int price_[SIDE * SIDE] = {};
        };

        Point plus(Point a, Point b) { return {a.x + b.x, a.z + b.z}; }

        // The shortest road from one of the gates of a yard to one of the ends, over the bridge if they are on different sides.
        std::vector<Point> connect(const Pathfinder& finder, const Plan& plan, Point yard, const std::vector<Gate>& gates, const std::vector<Gate>& ends, Point there) {
            const bool over = plan.river && plan.east_of_river(yard) != plan.east_of_river(there);
            const int side = plan.east_of_river(there) ? 1 : -1, east = side > 0 ? 2 : 6;
            const Point near{plan.bridge.x - side * 2 * KNOT, plan.bridge.z}, far{plan.bridge.x + side * 2 * KNOT, plan.bridge.z};
            std::vector<Point> best;
            for (const Gate& g : gates)
                for (const Gate& e : ends) {
                    const int in = (e.way + 4) % 8;
                    std::vector<Point> path = finder.way(plus(yard, g.at), g.way, over ? near : plus(there, e.at), over ? east : in);
                    if (over && !path.empty()) {
                        const std::vector<Point> rest = finder.way(far, east, plus(there, e.at), in);
                        if (rest.empty()) continue;
                        path.insert(path.end(), rest.begin(), rest.end());
                    }
                    if (!path.empty() && (best.empty() || path.size() < best.size())) best = path;
                }
            return best;
        }

        // From knots to a line: a few metres into the yard it starts in, corners cut into curves, a height for every point.
        Road pave(const World& world, const std::vector<Point>& knots, Point out, float (*land)(const World&, float, float)) {
            Road road;
            road.half = SITE_ROAD_HALF;
            road.line.push_back({float(knots[0].x - out.x * 5), float(knots[0].z - out.z * 5)});
            for (const Point& p : knots) road.line.push_back({float(p.x), float(p.z)});
            for (int round = 0; round < 2; round++) {
                std::vector<glm::vec2> finer{road.line.front()};
                for (size_t i = 0; i + 1 < road.line.size(); i++) {
                    finer.push_back(glm::mix(road.line[i], road.line[i + 1], 0.25f));
                    finer.push_back(glm::mix(road.line[i], road.line[i + 1], 0.75f));
                }
                finer.push_back(road.line.back());
                road.line = finer;
            }

            const size_t n = road.line.size();
            std::vector<bool> fixed(n, false);
            road.height.resize(n);
            for (size_t i = 0; i < n; i++) {
                const glm::vec2 p = road.line[i];
                road.height[i] = glm::clamp(land(world, p.x, p.y), 0.0f, 6.0f);
                const auto fix = [&](float h) { road.height[i] = h; fixed[i] = true; };
                if (world.has_quarry && glm::distance(p, glm::vec2(world.quarry.x, world.quarry.z)) < float(QUARRY_RADIUS) - 4.0f) fix(world.quarry.y);
                if (world.river && std::fabs(p.x - world.bridge.x) < BRIDGE_HALF + 5.0f && std::fabs(p.y - world.bridge.z) < 1.0f) fix(world.bridge.y);
                for (const Road& other : world.roads) {          // side by side with an older one: as high as that
                    float there = 0.0f;
                    if (road_distance(other, p.x, p.y, &there) < 2.0f * road.half + 6.5f) fix(there);
                }
                for (const Fenced& yard : world.yards) if (outside(yard, p.x, p.y) < 6.0f) fix(yard.middle.y);
            }
            const auto gap = [&](size_t i) { return glm::distance(road.line[i], road.line[i - 1]); };
            for (int round = 0; round < 40; round++)
                for (size_t i = 1; i + 1 < n; i++) if (!fixed[i]) road.height[i] = (road.height[i - 1] + 2.0f * road.height[i] + road.height[i + 1]) / 4.0f;
            for (int round = 0; round < 3; round++) {
                for (size_t i = 1; i < n; i++)
                    if (!fixed[i]) road.height[i] = glm::clamp(road.height[i], road.height[i - 1] - STEEPEST * gap(i), road.height[i - 1] + STEEPEST * gap(i));
                for (size_t i = n - 1; i > 0; i--)
                    if (!fixed[i - 1]) road.height[i - 1] = glm::clamp(road.height[i - 1], road.height[i] - STEEPEST * gap(i), road.height[i] + STEEPEST * gap(i));
            }
            return road;
        }

        // --- the ground -----------------------------------------------------------------------------
        // Each land as it was before anybody built there.
        float meadow_relief(const World& w, float x, float z) {
            const uint32_t s = w.seed;
            float h = noise(s, x / w.grain, z / w.grain) * w.hills + noise(s + 1, x / 9.0f, z / 9.0f) * 1.3f;
            if (w.river) h = glm::mix(0.3f, h, smooth(9.0f, 30.0f, std::fabs(x - river_centre(w, z))));
            return h + 14.0f * smooth(78.0f, WORLD_HALF, std::max(std::fabs(x), std::fabs(z)));
        }
        float tundra_relief(const World& w, float x, float z) {
            const uint32_t s = w.seed;
            float h = noise(s, x / (w.grain * 1.2f), z / w.grain) * w.hills + noise(s + 1, x / 8.0f, z / 13.0f) * 0.9f;
            return h + 18.0f * smooth(78.0f, WORLD_HALF, std::max(std::fabs(x), std::fabs(z))) * (0.6f + 0.8f * noise(s + 2, x / 12.0f, z / 12.0f));
        }
        float steppe_relief(const World& w, float x, float z) {
            const uint32_t s = w.seed;
            const float n = noise(s, x / w.grain, z / w.grain);
            float h = noise(s + 1, x / 40.0f, z / 40.0f) * 2.2f + noise(s + 2, x / 7.0f, z / 7.0f) * 0.35f;
            h += w.hills * (smooth(0.66f, 0.73f, n) + 0.7f * smooth(0.80f, 0.86f, n));
            return h + 9.0f * smooth(86.0f, 94.0f, std::max(std::fabs(x), std::fabs(z)));
        }

        float relief(const World& w, float x, float z) {
            float h = w.land == Land::Tundra ? tundra_relief(w, x, z) : w.land == Land::Steppe ? steppe_relief(w, x, z) : meadow_relief(w, x, z);
            if (w.hill.y > 0.0f) {                  // a landmark: a knoll, a crag or a table mountain
                const float d = glm::distance(glm::vec2(x, z), glm::vec2(w.hill.x, w.hill.z));
                h += w.hill.y * (w.land == Land::Meadow ? 1.0f - smooth(3.0f, 24.0f, d) : w.land == Land::Tundra ? 1.0f - smooth(1.0f, 15.0f, d) : 1.0f - smooth(11.0f, 14.0f, d));
            }
            if (w.lake.radius > 0.0f) h = glm::mix(0.3f, h, smooth(w.lake.radius - 1.0f, w.lake.radius + 12.0f, glm::distance(glm::vec2(x, z), w.lake.at)));
            return h;
        }

        // With the places that were levelled for something, but without roads.
        float levelled(const World& w, float x, float z) {
            float h = relief(w, x, z);
            if (w.has_quarry) h = glm::mix(w.quarry.y, h, smooth(float(QUARRY_RADIUS) - 5.0f, float(QUARRY_RADIUS) + 2.0f, glm::distance(glm::vec2(x, z), glm::vec2(w.quarry.x, w.quarry.z))));
            for (const Fenced& yard : w.yards) h = glm::mix(yard.middle.y, h, smooth(2.0f, 14.0f, outside(yard, x, z)));
            return h;
        }

        // --- putting it together --------------------------------------------------------------------
        void shift(Base& b, glm::vec3 by) {
            for (glm::vec3* p : {&b.cement, &b.sand, &b.gravel, &b.rebar, &b.tap, &b.scrap, &b.office, &b.shed, &b.spawn}) *p += by;
            for (glm::vec3& p : b.mold_home) p += by;
            for (glm::vec3& p : b.parking) p += by;
            for (Heap& h : b.heaps) h.pos += by;
        }

        // The usual yard around `middle`, as it is laid out in one of the maps drawn by hand.
        Base work_yard(Land layout, glm::vec3 middle) {
            Base b = land_info(layout).base;
            b.plots.clear();
            b.heaps = {{b.sand, Kind::Sand, 1.0f}, {b.gravel, Kind::Gravel, 1.0f}};
            shift(b, middle);
            return b;
        }

        // WLD-10: container, rats and vehicles move to the parking lot; the rest of the yard stays at the site.
        void park_at(Base& b, glm::vec3 lot) {
            b.office = lot + glm::vec3(0.0f, 0.0f, 13.0f);
            b.spawn = lot + glm::vec3(0.0f, 0.5f, 8.5f);
            const float x[VEHICLES] = {-9.5f, -4.75f, 4.75f, 9.5f};
            for (int i = 0; i < VEHICLES; i++) {
                b.parking[i] = lot + glm::vec3(x[i], 0.0f, 3.0f);
                b.parking_yaw[i] = 0.0f;
            }
        }

        void lay_river(Plan& plan, World& world, Dice& dice) {
            const int wide = 2 + dice.roll(5), narrow = 1 + dice.roll(2), swing = dice.chance(50) ? 1 : -1;
            plan.bridge = {KNOT * (dice.roll(7) - 3), KNOT * (dice.roll(9) - 4)};
            // it flows straight under the bridge: there both waves are at their peak
            const float z = float(plan.bridge.z), peak = glm::half_pi<float>() * float(swing);
            world.flow = {float(plan.bridge.x - swing * (wide + narrow)), float(wide), float(narrow), peak - 0.06f * z, peak - 0.13f * z};
            world.bridge = {float(plan.bridge.x), 0.0f, z};
            plan.river_low = plan.bridge.x - (swing > 0 ? 2 * (wide + narrow) : 0);
            plan.river_high = plan.bridge.x + (swing < 0 ? 2 * (wide + narrow) : 0);
        }

        // One throw of the dice. False: something does not fit.
        bool try_plan(Plan& plan, World& world, Dice& dice, Land layout, bool across) {
            if (plan.river) lay_river(plan, world, dice);
            // the river leaves little room, so everything is thrown onto the right bank at once
            const int bank = dice.chance(50) ? 1 : -1;
            const auto throw_on = [&](int side, int limit) {
                Point p = throw_point(dice, limit);
                if (plan.river) p.x = side * (limit - KNOT * dice.roll(3));
                return p;
            };
            plan.home = throw_on(bank, KNOTS * KNOT - plan.home_half);
            if (!plan.dry(plan.home, plan.home_half)) return false;
            if (plan.away) {
                plan.site = throw_on(across ? -bank : bank, KNOTS * KNOT - YARD);
                if (!plan.dry(plan.site, YARD) || apart(plan.site, plan.home) < plan.home_half + YARD + APART) return false;
                if (plan.river && (plan.east_of_river(plan.site) != plan.east_of_river(plan.home)) != across) return false;
            }
            if (plan.has_quarry) {                  // a second place worth a road; with a river it is on the other side
                plan.quarry = throw_on(-bank, 56);
                if (!plan.dry(plan.quarry, QUARRY_RADIUS) || apart(plan.quarry, plan.home) < plan.home_half + QUARRY_RADIUS + APART) return false;
                if (plan.away && apart(plan.quarry, plan.site) < YARD + QUARRY_RADIUS + APART) return false;
                if (plan.river && plan.east_of_river(plan.quarry) == plan.east_of_river(plan.home)) return false;
            }
            plan.lake_radius = 0;
            plan.has_hill = false;
            if (world.land == Land::Tundra) {
                const int radius = 10 + dice.roll(9);
                const Point at = throw_point(dice, 64);
                if (plan.free(at, radius)) { plan.lake = at; plan.lake_radius = radius; }
            }
            if (dice.chance(80)) {
                const Point at = throw_point(dice, 64);
                if (plan.free(at, HILL_RADIUS)) { plan.hill = at; plan.has_hill = true; }
            }

            const Pathfinder finder(world, plan, dice.state);
            std::vector<Gate> out = plan.away ? gates_of_lot() : gates_of(layout), in = gates_of(layout);
            std::rotate(out.begin(), out.begin() + dice.roll(int(out.size())), out.end());
            std::rotate(in.begin(), in.begin() + dice.roll(int(in.size())), in.end());
            plan.roads.clear();
            if (plan.away) {
                plan.roads.push_back(connect(finder, plan, plan.home, out, in, plan.site));
                if (plan.roads.back().empty()) return false;
            }
            if (plan.has_quarry) {
                std::vector<Gate> anywhere;
                for (const int way : {0, 2, 4, 6}) anywhere.push_back({{0, 0}, way});
                if (plan.away) std::rotate(out.begin(), out.begin() + 1, out.end());      // by another gate, if there is one
                plan.roads.push_back(connect(finder, plan, plan.home, out, anywhere, plan.quarry));
                if (plan.roads.back().empty()) return false;
            }
            return true;
        }

        // From the plan to things that stand somewhere.
        void stake_out(World& world, const Plan& plan, Land layout, float site_y, Dice& dice) {
            const glm::vec3 home(float(plan.home.x), 0.0f, float(plan.home.z)), site = plan.away ? glm::vec3(float(plan.site.x), site_y, float(plan.site.z)) : home;
            world.away = plan.away;
            world.base = work_yard(layout, site);
            if (plan.away) park_at(world.base, home);
            world.yards.clear();
            const auto fence_in = [&](glm::vec3 middle, int half, const std::vector<Gate>& gates) {
                Fenced f{middle, float(half), {}};
                for (const Gate& g : gates) f.gates.push_back({float(g.at.x), float(g.at.z)});
                world.yards.push_back(f);
            };
            fence_in(home, plan.home_half, plan.away ? gates_of_lot() : gates_of(layout));
            if (plan.away) fence_in(site, YARD, gates_of(layout));
            world.lake = {{float(plan.lake.x), float(plan.lake.z)}, float(plan.lake_radius)};
            world.hill = plan.has_hill ? glm::vec3(float(plan.hill.x), 7.0f + float(dice.roll(6)), float(plan.hill.z)) : glm::vec3(0.0f);
            world.has_quarry = plan.has_quarry;
            if (plan.has_quarry) {
                world.quarry = {float(plan.quarry.x), 0.0f, float(plan.quarry.z)};
                world.base.heaps.push_back({world.quarry + glm::vec3(5.0f, 0.0f, -6.5f), Kind::Sand, QUARRY_HEAP});
                world.base.heaps.push_back({world.quarry + glm::vec3(5.0f, 0.0f, 6.5f), Kind::Gravel, QUARRY_HEAP});
            }
            world.roads.clear();
            for (const std::vector<Point>& knots : plan.roads) {
                if (knots.size() < 2) continue;
                const Point d{(knots[1].x - knots[0].x) / KNOT, (knots[1].z - knots[0].z) / KNOT};
                world.roads.push_back(pave(world, knots, d, levelled));
            }
        }

        // Neither steep nor tilted anywhere, or a truck might fall over.
        bool roads_are_good(const World& world) {
            for (const Road& road : world.roads)
                for (size_t i = 0; i + 1 < road.line.size(); i++) {
                    const glm::vec2 a = road.line[i], d = glm::normalize(road.line[i + 1] - a);
                    if (world.river && std::fabs(a.x - world.bridge.x) < BRIDGE_HALF + 1.0f && std::fabs(a.y - world.bridge.z) < 0.5f) continue;
                    const float here = world_height(world, a.x, a.y);
                    if (std::fabs(world_height(world, a.x + d.x * 2, a.y + d.y * 2) - here) > 0.42f) return false;
                    for (const float side : {-2.0f, 2.0f}) if (std::fabs(world_height(world, a.x - d.y * side, a.y + d.x * side) - here) > 0.4f) return false;
                }
            return true;
        }
    }

    glm::vec3 foundation_spot(Land layout, int cols, int rows) {
        const bool deep = rows > 2, wide = cols > 3;
        switch (layout) {
            case Land::Tundra: return {wide ? -10.0f : -8.0f, 0.0f, deep ? -1.5f : 0.0f};
            case Land::Steppe: return {wide ? -2.0f : 0.0f, 0.0f, deep ? 9.0f : 8.0f};
            default: return yard::FOUNDATION + glm::vec3(0.0f, 0.0f, deep ? -1.5f : 0.0f);
        }
    }

    std::shared_ptr<const World> make_world(Land land, uint32_t seed, int cols, int rows, Distance distance) {
        const auto made = std::make_shared<World>();
        World& world = *made;
        world.land = land;
        world.seed = seed;
        Dice dice{scramble(seed) ^ uint32_t(land) * 0x51ED270Bu};
        const Land layout = Land(dice.roll(3));
        const bool away = distance == Distance::Any ? dice.chance(FAR_CHANCE) : distance != Distance::Near;
        bool across = false;
        const float site_y = land == Land::Meadow || land == Land::Tundra || land == Land::Steppe ? 0.5f * float(dice.roll(5)) : 0.0f;
        world.hills = land == Land::Steppe ? 5.0f + float(dice.roll(5)) : 3.5f + float(dice.roll(5));
        world.grain = 20.0f + float(dice.roll(14));

        bool fits = false;
        const uint32_t first = dice.state;
        for (int i = 0; i < ATTEMPTS && !fits; i++) {
            dice.state = scramble(first + uint32_t(i) * 0x9E3779B1u);       // on their own the dice may go round in circles
            across = land == Land::Meadow && away && (distance == Distance::Across || dice.chance(50));
            Plan plan;
            plan.away = away;
            plan.home_half = away ? LOT : YARD;
            plan.river = world.river = land == Land::Meadow;
            plan.has_quarry = !away || (plan.river && !across);
            if (!try_plan(plan, world, dice, layout, across)) continue;
            stake_out(world, plan, layout, site_y, dice);
            fits = roads_are_good(world);
        }
        if (!fits) {                                // never seen; a yard in the middle of nowhere is still a yard
            world.river = false;
            stake_out(world, Plan{}, layout, 0.0f, dice);
        }
        world.across = world.away && across;
        world.site = world.yards.back().middle + foundation_spot(layout, cols, rows);
        return made;
    }

    float road_distance(const Road& road, float x, float z, float* height) {
        const glm::vec2 p(x, z);
        float best = 1e9f;
        for (size_t i = 0; i + 1 < road.line.size(); i++) {
            const glm::vec2 d = road.line[i + 1] - road.line[i];
            const float t = glm::clamp(glm::dot(p - road.line[i], d) / glm::dot(d, d), 0.0f, 1.0f);
            const float away = glm::distance(p, road.line[i] + d * t);
            if (away >= best) continue;
            best = away;
            if (height) *height = glm::mix(road.height[i], road.height[i + 1], t);
        }
        return best;
    }

    bool on_a_road(const World& world, float x, float z, float margin) {
        for (const Road& road : world.roads) if (road_distance(road, x, z) < road.half + margin) return true;
        return false;
    }

    float world_height(const World& world, float x, float z) {
        float h = levelled(world, x, z);
        for (const Road& road : world.roads) {
            float there = 0.0f;
            const float off = road_distance(road, x, z, &there);
            h = glm::mix(there, h, smooth(road.half + 1.6f, road.half + 9.0f, off));
        }
        for (const Fenced& yard : world.yards) h = glm::mix(yard.middle.y, h, smooth(1.5f, 4.5f, outside(yard, x, z)));      // a road close by does not tilt it
        return world.river ? glm::mix(-2.8f, h, smooth(3.0f, 11.0f, std::fabs(x - river_centre(world, z)))) : h;
    }

    // --- what stands around -------------------------------------------------------------------------
    namespace {
        // From post to post, so that neighbouring panels meet on a slope. Open where the gates are.
        void fence(std::vector<Placed>* out, const World& w, const Fenced& yard) {
            const float H = yard.half;
            for (int side = 0; side < 4; side++) {
                const bool along_z = side % 2;
                const float edge = side < 2 ? -H : H;
                for (float t = -H + 1.25f; t < H; t += 2.5f) {
                    const glm::vec2 local = along_z ? glm::vec2(edge, t) : glm::vec2(t, edge);
                    bool gate = false;
                    for (const glm::vec2& g : yard.gates) gate = gate || glm::distance(g, local) < GATE_HALF;
                    if (gate) continue;
                    const float x = yard.middle.x + local.x, z = yard.middle.z + local.y;
                    const glm::vec3 a = along_z ? on_ground(w, x, z + 1.25f) : on_ground(w, x - 1.25f, z);
                    const glm::vec3 b = along_z ? on_ground(w, x, z - 1.25f) : on_ground(w, x + 1.25f, z);
                    out->push_back({Decor::Fence, (a + b) * 0.5f, along_z ? glm::half_pi<float>() : 0.0f, 1.0f, std::atan2(b.y - a.y, 2.5f)});
                }
            }
            // a flag on both sides of every gate shows from afar where to go
            for (const glm::vec2& g : yard.gates) {
                const bool along_z = std::fabs(g.x) == H;
                for (const float side : {-6.0f, 6.0f}) {
                    const glm::vec2 at = g * (1.0f - 1.2f / H) + (along_z ? glm::vec2(0, side) : glm::vec2(side, 0));
                    out->push_back({Decor::Banner, on_ground(w, yard.middle.x + at.x, yard.middle.z + at.y), along_z ? glm::half_pi<float>() : 0.0f});
                }
            }
        }

        struct Growth { Decor kind; int share; float apart; bool in_groves; };
        std::vector<Growth> growth_of(const World& w, Dice& dice) {
            const int mood = dice.roll(25);          // more of this or more of that
            switch (w.land) {
                case Land::Tundra: return {{Decor::SnowPine, 35 + mood, 3.2f, true}, {Decor::Rock, 25 - mood / 2, 2.0f, false}, {Decor::Drift, 40 - mood / 2, 2.0f, false}};
                case Land::Steppe: return {{Decor::Saxaul, 8 + mood, 3.2f, true}, {Decor::Rock, 22 - mood / 2, 2.0f, false}, {Decor::Hay, 70 - mood / 2, 2.0f, false}};
                default: return {{Decor::Pine, 15 + mood, 3.2f, true}, {Decor::Birch, 39 - mood, 3.2f, true}, {Decor::Bush, 16, 1.8f, false}, {Decor::Rock, 9, 1.8f, false}, {Decor::Grass, 21, 1.8f, false}};
            }
        }

        // Where nothing may stand: yards, roads, quarry, water, ice.
        bool taken(const World& w, float x, float z, float margin) {
            for (const Fenced& yard : w.yards) if (outside(yard, x, z) < 1.0f + margin) return true;
            if (w.has_quarry && glm::distance(glm::vec2(x, z), glm::vec2(w.quarry.x, w.quarry.z)) < float(QUARRY_RADIUS) - 3.0f + margin) return true;
            if (w.lake.radius > 0.0f && glm::distance(glm::vec2(x, z), w.lake.at) < w.lake.radius + 1.0f + margin) return true;
            if (w.river && (std::fabs(x - river_centre(w, z)) < 8.0f + margin || (std::fabs(x - w.bridge.x) < 20.0f && std::fabs(z - w.bridge.z) < 5.0f + margin))) return true;
            return on_a_road(w, x, z, 1.5f + margin);
        }

        void plant(std::vector<Placed>* out, const World& w) {
            Dice dice{scramble(w.seed + 77u)};
            const std::vector<Growth> growth = growth_of(w, dice);
            const int wanted = 300 + dice.roll(120);
            const size_t fixed = out->size();
            const uint32_t s = w.seed + 100u;
            for (int n = 0; n < 2200 && out->size() < fixed + size_t(wanted); n++) {
                const float x = (hash(s, n, 1) * 2.0f - 1.0f) * (WORLD_HALF - 6.0f), z = (hash(s, n, 2) * 2.0f - 1.0f) * (WORLD_HALF - 6.0f);
                int pick = int(hash(s, n, 3) * 99.99f);
                const Growth* kind = &growth.back();
                for (const Growth& g : growth) { if (pick < g.share) { kind = &g; break; } pick -= g.share; }
                if (kind->in_groves && noise(s, x / 17.0f, z / 17.0f) < 0.42f) continue;        // woods and clearings
                if (taken(w, x, z, 1.0f)) continue;
                bool crowded = false;
                for (size_t k = fixed; k < out->size() && !crowded; k++)
                    crowded = glm::length(glm::vec2((*out)[k].pos.x - x, (*out)[k].pos.z - z)) < kind->apart;
                if (crowded) continue;
                out->push_back({kind->kind, on_ground(w, x, z) - glm::vec3(0, 0.05f, 0), hash(s, n, 4) * glm::two_pi<float>(), 0.75f + 0.65f * hash(s, n, 5)});
            }
        }
    }

    std::vector<Placed> world_scenery(const World& w) {
        std::vector<Placed> out;
        for (const Fenced& yard : w.yards) fence(&out, w, yard);
        plant(&out, w);
        return out;
    }
}
