// CON-09: contracts nobody wrote. A generated one is a pure function of its number, so host, guests and saves only
// pass the number around. Changing what a number means breaks saved sites: `test_generated_contracts` pins one.
#include <algorithm>
#include <memory>
#include <unordered_map>

#include <glm/gtc/constants.hpp>

#include "dice.hpp"
#include "rules.hpp"
#include "worldgen.hpp"

namespace rats {
    using namespace tune;

    namespace {
        // Numbers of generated contracts: bit 30, then what is left of the older kinds. Each kind starts where the category
        // of the one before would be 3, and has less room for its seed:
        //   category | place on the board | seed (26 bits)        on the maps drawn by hand
        //   3 | category | place | seed (24 bits)                 in a world of its own (WLD-08)
        //   3 | 3 | category | place | seed (22 bits)             on the maps drawn by hand, with lamps (ELE-07)
        //   3 | 3 | 3 | category | place | seed (20 bits)         in a world of its own, with lamps
        //   3 | 3 | 3 | 3 | category | lamps (1 bit) | place | seed (17 bits)     since 0.19: in a world of its own, medium to
        //                                                  gigantic, with stairs inside the house (ASM-14) and larger plans
        // Every other field but the seed has 2 bits. By hand, but elsewhere: bit 29 | place in contracts() (5 bits) | seed (24 bits).
        constexpr int GENERATED = 1 << 30, MOVED = 1 << 29, MOVED_BITS = 24;
        static_assert(MAX_CONTRACTS == 1 << 5);
        struct Number { bool world, lamps, indoors; int category, place; };
        constexpr int NEW_SEED = 17, NEW_PREFIX = int((1u << 30) - (1u << 22));
        constexpr int seed_bits(bool world, bool lamps) { return 26 - (world ? 2 : 0) - (lamps ? 4 : 0); }
        Number number_of(int id) {
            Number n{};
            int at = 28;
            while (at > 22 && (id >> at & 3) == 3) at -= 2;
            if (at == 22 && (id >> at & 3) == 3) {
                n.world = n.indoors = true;
                n.category = id >> (NEW_SEED + 3) & 3;           // small ones are not among them
                n.lamps = id >> (NEW_SEED + 2) & 1;
                n.place = id >> NEW_SEED & 3;
                return n;
            }
            n.world = at == 26 || at == 22;
            n.lamps = at <= 24;
            n.category = id >> at & 3;
            n.place = id >> (at - 2) & 3;
            return n;
        }
        int make_number(bool world, bool lamps, Category category, int place, uint32_t hash) {
            const int bits = seed_bits(world, lamps), prefix = int((1u << 30) - (1u << (bits + 4)));      // all the 3s
            return GENERATED | prefix | int(category) << (bits + 2) | place << bits | int(hash & ((1u << bits) - 1));
        }
        int make_indoors(bool lamps, Category category, int place, uint32_t hash) {
            return GENERATED | NEW_PREFIX | int(category) << (NEW_SEED + 3) | int(lamps) << (NEW_SEED + 2) | place << NEW_SEED | int(hash & ((1u << NEW_SEED) - 1));
        }
        constexpr int MAX_COLS = 8, MAX_ROWS = 5, OLD_COLS = 4, OLD_ROWS = 3;      // the dice for the old ones are thrown for the old size
        static_assert(OFFERS == 4);

        enum class Style : uint8_t { Rooms, Open, Dark };      // Open: no front walls. Dark: no windows, good for wide molds.
        struct Theme { const char* name; const char* order; Style style; };

        const Theme THEMES[4][2 * OFFERS] = {
            {{"Tram Shelter", "TRAM WAS CANCELLED. SHELTER WAS NOT. LEAVE THE FRONT OPEN.", Style::Open},
             {"Onion Kiosk", "CITIZENS QUEUE WITHOUT KNOWING FOR WHAT. GIVE THEM A KIOSK.", Style::Rooms},
             {"Watchman's Lodge", "WATCHMAN HAS NOTHING TO WATCH. BUILD LODGE, THEN HE WATCHES LODGE.", Style::Rooms},
             {"Tool Shed", "TOOLS MISSING SINCE SPRING. SHED WILL ATTRACT THEM. NO WINDOWS.", Style::Dark},
             {"Village Post Office", "ALL LETTERS ARRIVE HERE. NONE LEAVE. BUILD ACCORDINGLY.", Style::Rooms},
             {"Market Stall of Plenty", "PLENTY EXPECTED ANY DAY. STALL MUST BE READY. FRONT STAYS OPEN.", Style::Open},
             {"First Aid Post", "RATS KEEP FALLING OFF THINGS. BUILD FIRST AID POST. DO NOT FALL OFF IT.", Style::Rooms},
             {"Beekeeper's Cabin", "BEES HAVE HOUSING. BEEKEEPER DOES NOT. CORRECT THIS.", Style::Rooms}},
            {{"Village School", "CHILDREN HAVE LEARNED EVERYTHING ABOUT MUD. BUILD CLASSROOMS.", Style::Rooms},
             {"Public Bathhouse", "CITIZENS REPORT SMELL OF ONION. MINISTRY SEES NO PROBLEM. BUILD BATHHOUSE ANYWAY.", Style::Rooms},
             {"Onion Warehouse", "HARVEST EXCEEDS PLAN. PLAN HAD NO ROOF. KEEP LIGHT OUT.", Style::Dark},
             {"House of Culture", "CULTURE ARRIVES BY TRUCK. IT NEEDS A HOUSE. ACCORDION INCLUDED.", Style::Rooms},
             {"Workers' Hostel", "WORKERS SLEEP IN SHIFTS IN ONE BED. BUILD MORE ROOMS. BED FOLLOWS.", Style::Rooms},
             {"Pickling Works", "ONIONS WISH TO BE PICKLED. NEIGHBOURS WISH FOR WALLS.", Style::Rooms},
             {"Repair Workshop", "TRACTOR HAS WAITED SINCE LAST PLAN. BUILD WORKSHOP AROUND IT.", Style::Dark},
             {"District Polyclinic", "DOCTOR PRESCRIBES FRESH AIR AND CONCRETE. SUPPLY THE CONCRETE.", Style::Rooms}},
            {{"Residential Block", "NINETY FAMILIES SHARE ONE KITCHEN. THEY NO LONGER SPEAK. BUILD MORE KITCHENS.", Style::Rooms},
             {"Terraced House of Tomorrow", "ARCHITECT DROPPED THE MODEL. MINISTER LIKED IT. BUILD AS DROPPED.", Style::Rooms},
             {"Grand Onion Hotel", "FOREIGN GUEST EXPECTED. ONE. HE MUST SEE MANY WINDOWS.", Style::Rooms},
             {"Institute of Applied Onions", "SCIENTISTS CRY AT WORK. CAUSE UNDER INVESTIGATION. BUILD THEM AN INSTITUTE.", Style::Rooms},
             {"Ministry Annex", "MINISTRY OF FORMS HAS RUN OUT OF ROOM FOR FORMS. FORM FOR THIS REQUEST FOLLOWS.", Style::Rooms},
             {"Central Onion Silo", "STRATEGIC RESERVE LIES IN THE OPEN. SPIES HAVE ALREADY WEPT. NO WINDOWS.", Style::Dark},
             {"Sanatorium Healthy Bulb", "HEROES OF LABOUR NEED REST. NOISE OF CONSTRUCTION WILL SOOTHE THEM.", Style::Rooms},
             {"Monument to the Unknown Rat", "MONUMENT MUST BE HABITABLE. HOUSING PLAN IS BEHIND. COMBINE BOTH.", Style::Rooms}},
            {{"Palace of the Onion Congress", "TEN THOUSAND DELEGATES WILL APPLAUD FOR SIX DAYS. BUILD ROOMS TO REST THE PAWS.", Style::Rooms},
             {"Long House of Friendship", "ALL NATIONS LIVE UNDER ONE ROOF. ROOF IS MISSING. SO IS THE HOUSE.", Style::Rooms},
             {"Combine for Heavy Onions", "ONIONS HAVE GROWN BEYOND ALL FORMS. ENLARGE THE BUILDING, NOT THE FORMS.", Style::Dark},
             {"University of Concrete", "PROFESSORS PROVED THAT IT HOLDS. NOW POUR IT.", Style::Rooms},
             {"Tower of the Eighth Plan", "SEVEN PLANS WERE FULFILLED ON PAPER. THIS ONE GETS WALLS.", Style::Rooms},
             {"Ministry of Everything Else", "NOBODY KNOWS WHAT IT DOES. IT DOES A LOT OF IT. SPARE NO CORRIDOR.", Style::Rooms},
             {"Microdistrict in One House", "ARCHITECT WAS TOLD TO SAVE PAPER. WHOLE DISTRICT IS NOW ONE DRAWING.", Style::Rooms},
             {"The Really Large House", "MINISTER ASKED FOR A LARGE HOUSE. THEN HE SPREAD HIS ARMS FURTHER.", Style::Rooms}}};

        const char* const CLOSINGS[] = {
            "PLOT IS ACROSS THE RIVER.",                  // the first one is only used where it is true
            "HURRY.", "NO EXCUSES.", "DO NOT REPLY.", "PHOTOGRAPHER ARRIVES FRIDAY.",
            "LAST BRIGADE SENDS REGARDS FROM HOSPITAL.", "ONIONS ARE COUNTING ON YOU.", "PREVIOUS TELEGRAM WAS A MISTAKE."};

        const char* const AWAY = "SITE IS DOWN THE ROAD. BRING EVERYTHING ALONG.";     // WLD-10

        // From little to much work; the place on the board picks the quarter.
        struct Size { int cols, rows, storeys; };
        const std::vector<Size> SIZES[4] = {
            {{1, 1, 1}, {1, 1, 1}, {2, 1, 1}, {3, 1, 1}},
            {{2, 2, 1}, {4, 1, 1}, {2, 1, 2}, {3, 2, 1}, {3, 1, 2}, {4, 2, 1}, {2, 2, 2}, {3, 2, 2}},
            {{2, 2, 3}, {3, 2, 3}, {2, 2, 4}, {4, 2, 3}, {3, 2, 4}, {3, 3, 3}, {2, 2, 5}, {4, 2, 4}, {3, 2, 5}, {4, 3, 3}},
            {{4, 3, 5}, {5, 3, 5}, {4, 4, 5}, {6, 3, 6}, {5, 4, 6}, {8, 3, 5}, {6, 4, 7}, {8, 3, 7}, {6, 5, 7}, {8, 4, 7}, {7, 5, 8}, {8, 5, 8}}};

        // How many storeys stand on each room of the ground plan. Upper floors never reach over lower ones.
        struct Massing {
            int cols = 1, rows = 1;
            int height[MAX_ROWS][MAX_COLS] = {};
            int start[2] = {};                            // the first room when coming off the stairs
            struct Well { int r, c, way; };               // ASM-14: a room full of stairs, and the STEP its front faces
            std::vector<Well> wells;
            int at(int r, int c) const { return r < 0 || c < 0 || r >= rows || c >= cols ? 0 : height[r][c]; }
            const Well* well_at(int r, int c) const {
                for (const Well& w : wells) if (w.r == r && w.c == c) return &w;
                return nullptr;
            }
            bool keeps(int r, int c) const;               // stairs, and the rooms they lead to, stand on every storey
        };
        constexpr int STEP[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
        bool Massing::keeps(int r, int c) const {
            if (r == start[0] && c == start[1]) return true;
            for (const Well& w : wells) if ((w.r == r && w.c == c) || (w.r + STEP[w.way][0] == r && w.c + STEP[w.way][1] == c)) return true;
            return false;
        }

        // Whether rats can walk from the stairs to every room of every storey, and never through a stairwell.
        bool connected(const Massing& m, int storeys) {
            for (int s = 0; s < storeys; s++) {
                bool seen[MAX_ROWS][MAX_COLS] = {};
                std::vector<std::pair<int, int>> open = {{m.start[0], m.start[1]}};
                if (m.at(m.start[0], m.start[1]) <= s) return false;
                seen[m.start[0]][m.start[1]] = true;
                while (!open.empty()) {
                    const auto [r, c] = open.back();
                    open.pop_back();
                    for (const auto& d : STEP) {
                        const int y = r + d[0], x = c + d[1];
                        if (m.at(y, x) <= s || seen[y][x] || m.well_at(y, x)) continue;
                        seen[y][x] = true;
                        open.push_back({y, x});
                    }
                }
                for (int r = 0; r < m.rows; r++)
                    for (int c = 0; c < m.cols; c++) if (m.height[r][c] > s && !seen[r][c] && !m.well_at(r, c)) return false;
            }
            return true;
        }

        // Takes storeys off some rooms: courtyards, terraces, towers. At least two thirds of the building stay.
        void carve(Massing& m, Dice& dice, int storeys, int cuts) {
            int spare = m.rows * m.cols * storeys / 3;
            for (int i = 0; i < cuts; i++) {
                const int r = dice.roll(m.rows), c = dice.roll(m.cols);
                const int was = m.height[r][c];
                if (was == 0 || m.keeps(r, c)) continue;
                const int now = std::max(dice.roll(was), was - spare);
                if (now == was) continue;
                bool way_out = false;                         // nobody shall fall into a pit with four walls
                for (const auto& d : STEP) way_out = way_out || m.at(r + d[0], c + d[1]) <= now;
                m.height[r][c] = now;
                if (!way_out || !connected(m, storeys)) m.height[r][c] = was;
                else spare -= was - now;
            }
        }

        // ASM-14: a stairwell, two in a long building, each with its front to a room and in nobody's way.
        void place_wells(Massing& m, Dice& dice, int storeys) {
            for (int n = m.cols > 5 ? 2 : 1; n > 0; n--) {
                std::vector<Massing::Well> places;
                for (int r = 0; r < m.rows; r++)
                    for (int c = 0; c < m.cols; c++)
                        for (int way = 0; way < 4; way++) {
                            const int y = r + STEP[way][0], x = c + STEP[way][1];
                            if (!m.at(y, x) || m.keeps(r, c) || m.well_at(y, x)) continue;
                            if (!m.wells.empty() && std::abs(c - m.wells[0].c) < m.cols / 2) continue;
                            Massing with = m;
                            with.wells.push_back({r, c, way});
                            if (m.wells.empty()) { with.start[0] = y; with.start[1] = x; }
                            if (connected(with, storeys)) places.push_back({r, c, way});
                        }
                if (places.empty()) return;
                const Massing::Well well = places[size_t(dice.roll(int(places.size())))];
                if (m.wells.empty()) { m.start[0] = well.r + STEP[well.way][0]; m.start[1] = well.c + STEP[well.way][1]; }
                m.wells.push_back(well);
            }
        }

        // What is left to know once the walls stand, to hang lamps where a cable reaches (ELE-07).
        struct Halls {
            std::vector<int> to_stairs;                   // for each slot, slabs only: rooms to walk through from the next stairwell, or -1
            std::vector<int> way_in;                      // slabs of the ground floor from the front door in the west to the stairs
        };

        void raise(Contract& c, const Massing& m, Dice& dice, Style style, int storeys, bool indoors, Halls* halls) {
            const float left = -float(m.cols) / 2 * PANEL_PITCH, back = -float(m.rows) / 2 * PANEL_PITCH, side = glm::half_pi<float>();
            const int glass = style == Style::Dark ? 0 : 45 + dice.roll(45);
            // the outside looks the same on every floor
            bool window_x[MAX_ROWS + 1][MAX_COLS], window_z[MAX_ROWS][MAX_COLS + 1];
            const int all_rows = indoors ? MAX_ROWS : OLD_ROWS, all_cols = indoors ? MAX_COLS : OLD_COLS;
            for (int r = 0; r <= all_rows; r++) for (int col = 0; col < all_cols; col++) window_x[r][col] = dice.chance(glass);
            for (int r = 0; r < all_rows; r++) for (int col = 0; col <= all_cols; col++) window_z[r][col] = dice.chance(glass);
            const bool long_house = indoors && m.cols > OLD_COLS;

            // front doors, on the side the yard is on
            std::vector<std::pair<int, int>> fronts;
            for (int r = 0; r < m.rows; r++)
                for (int col = 0; col < m.cols; col++) {
                    if (!m.at(r, col) || m.at(r + 1, col)) continue;
                    bool outside = !m.well_at(r, col);                       // and not in a courtyard
                    for (int y = r + 1; y < m.rows; y++) outside = outside && !m.at(y, col);
                    if (!indoors || outside) fronts.push_back({r, col});
                }
            bool front[MAX_ROWS][MAX_COLS] = {};
            std::pair<int, int> entrance = fronts.front();
            for (int n = long_house && m.cols > 5 ? 3 : m.cols > 2 ? 2 : 1, i = 0; i < n; i++) {
                std::vector<std::pair<int, int>> from = fronts;
                if (long_house && i == 0) std::erase_if(from, [&](const auto& f) { return f.second > m.cols / 2; });      // the mains are in the west
                const auto [r, col] = (from.empty() ? fronts : from)[size_t(dice.roll(int((from.empty() ? fronts : from).size())))];
                front[r][col] = true;
                if (i == 0) entrance = {r, col};
            }

            int below[MAX_ROWS][MAX_COLS] = {};
            for (int s = 0; s < storeys; s++) {
                // doors along a random tree through the rooms, starting at the stairs
                bool door_x[MAX_ROWS + 1][MAX_COLS] = {}, door_z[MAX_ROWS][MAX_COLS + 1] = {}, seen[MAX_ROWS][MAX_COLS] = {};
                std::vector<std::pair<int, int>> open = {{m.start[0], m.start[1]}};
                seen[m.start[0]][m.start[1]] = true;
                if (long_house)                                                  // a corridor from one end to the other
                    for (const int way : {-1, 1})
                        for (int col = m.start[1] + way; m.at(m.start[0], col) > s && !m.well_at(m.start[0], col); col += way) {
                            door_z[m.start[0]][std::max(col, col - way)] = seen[m.start[0]][col] = true;
                            open.push_back({m.start[0], col});
                        }
                while (!open.empty()) {
                    const size_t pick = size_t(dice.roll(int(open.size())));
                    const auto [r, col] = open[pick];
                    open.erase(open.begin() + long(pick));
                    for (const auto& d : STEP) {
                        const int y = r + d[0], x = col + d[1];
                        if (m.at(y, x) <= s || seen[y][x] || m.well_at(y, x)) continue;
                        seen[y][x] = true;
                        if (d[0]) door_x[std::max(r, y)][col] = true;
                        else door_z[r][std::max(col, x)] = true;
                        open.push_back({y, x});
                    }
                }

                for (const Massing::Well& w : m.wells) {
                    if (STEP[w.way][0]) door_x[std::max(w.r, w.r + STEP[w.way][0])][w.c] = true;
                    else door_z[w.r][std::max(w.c, w.c + STEP[w.way][1])] = true;
                }

                // a wall between two places; `a` and `b` are the storeys standing there. `shut`: the side of a stairwell
                const auto kind = [&](int a, int b, bool door, bool window, bool shut) {
                    if (door) return Kind::PanelDoor;
                    if (shut) return window && std::min(a, b) <= s ? Kind::PanelWindow : Kind::PanelWall;
                    if (a > s && b > s) return dice.chance(30) ? Kind::PanelDoor : Kind::PanelWall;
                    if (s > 0 && std::min(a, b) == s && dice.chance(40)) return Kind::PanelDoor;       // onto the terrace
                    return window ? Kind::PanelWindow : Kind::PanelWall;
                };
                const auto rests_on = [&](int r0, int c0, int r1, int c1) {
                    std::vector<int> on;
                    if (s > 0 && m.at(r0, c0) >= s) on.push_back(below[r0][c0]);
                    if (s > 0 && m.at(r1, c1) >= s) on.push_back(below[r1][c1]);
                    return on;
                };
                // stairs come first: the walls can be put up around them
                std::vector<int> flights;
                for (const Massing::Well& w : m.wells) {
                    if (s + 1 >= storeys) break;
                    constexpr float FACING[4] = {glm::pi<float>(), 0.0f, glm::half_pi<float>(), -glm::half_pi<float>()};      // as STEP
                    flights.push_back(add_slot(c, Kind::PanelStairs, left + (float(w.c) + 0.5f) * PANEL_PITCH, back + (float(w.r) + 0.5f) * PANEL_PITCH, FACING[w.way], s, s ? std::vector<int>{below[w.r][w.c]} : std::vector<int>{}));
                }
                int wall_x[MAX_ROWS + 1][MAX_COLS], wall_z[MAX_ROWS][MAX_COLS + 1];
                for (auto& line : wall_x) for (int& w : line) w = -1;
                for (auto& line : wall_z) for (int& w : line) w = -1;
                for (int r = 0; r <= m.rows; r++)
                    for (int col = 0; col < m.cols; col++) {
                        const int a = m.at(r - 1, col), b = m.at(r, col);
                        if (std::max(a, b) <= s) continue;
                        const bool facing_us = a > s && b <= s;
                        if (style == Style::Open && facing_us) continue;
                        const Kind k = kind(a, b, door_x[r][col] || (s == 0 && facing_us && front[r - 1][col]), window_x[r][col], m.well_at(r - 1, col) || m.well_at(r, col));
                        wall_x[r][col] = add_slot(c, k, left + (float(col) + 0.5f) * PANEL_PITCH, back + float(r) * PANEL_PITCH, 0, s, rests_on(r - 1, col, r, col));
                    }
                for (int r = 0; r < m.rows; r++)
                    for (int col = 0; col <= m.cols; col++) {
                        const int a = m.at(r, col - 1), b = m.at(r, col);
                        if (std::max(a, b) <= s) continue;
                        const bool stairs = storeys > 1 && m.wells.empty() && r == m.start[0] && col == m.cols;                // ASM-09
                        const Kind k = kind(a, b, door_z[r][col] || stairs, window_z[r][col], m.well_at(r, col - 1) || m.well_at(r, col));
                        wall_z[r][col] = add_slot(c, k, left + float(col) * PANEL_PITCH, back + (float(r) + 0.5f) * PANEL_PITCH, side, s, rests_on(r, col - 1, r, col));
                    }
                for (int r = 0; r < m.rows; r++)
                    for (int col = 0; col < m.cols; col++) {
                        if (m.height[r][col] <= s) continue;
                        std::vector<int> walls;
                        for (int w : {wall_x[r][col], wall_x[r + 1][col], wall_z[r][col], wall_z[r][col + 1]}) if (w >= 0) walls.push_back(w);
                        const Massing::Well* well = s + 1 < storeys ? m.well_at(r, col) : nullptr;
                        float yaw = 0.0f;
                        if (well) {
                            const int flight = flights[size_t(well - m.wells.data())];
                            walls.push_back(flight);
                            yaw = c.slots[size_t(flight)].yaw;
                        }
                        below[r][col] = add_slot(c, well ? Kind::PanelWell : Kind::PanelSlab, left + (float(col) + 0.5f) * PANEL_PITCH, back + (float(r) + 0.5f) * PANEL_PITCH, yaw, s, walls);
                    }
                if (m.wells.empty() || !halls) continue;

                // how far it is through the doors that are there now
                const auto door = [&](int slot) { return slot >= 0 && c.slots[size_t(slot)].kind == Kind::PanelDoor; };
                const auto walk = [&](std::vector<std::pair<int, int>> from, int (&rooms)[MAX_ROWS][MAX_COLS], std::pair<int, int> (*last)[MAX_COLS]) {
                    for (auto& line : rooms) for (int& n : line) n = -1;
                    for (const auto& [r, col] : from) rooms[r][col] = 0;
                    for (size_t i = 0; i < from.size(); i++) {
                        const auto [r, col] = from[i];
                        for (const auto& d : STEP) {
                            const int y = r + d[0], x = col + d[1];
                            if (m.at(y, x) <= s || rooms[y][x] >= 0 || m.well_at(y, x)) continue;
                            if (!door(d[0] ? wall_x[std::max(r, y)][col] : wall_z[r][std::max(col, x)])) continue;
                            rooms[y][x] = rooms[r][col] + 1;
                            if (last) last[y][x] = {r, col};
                            from.push_back({y, x});
                        }
                    }
                };
                int rooms[MAX_ROWS][MAX_COLS];
                std::vector<std::pair<int, int>> ends;
                for (const Massing::Well& w : m.wells) ends.push_back({w.r + STEP[w.way][0], w.c + STEP[w.way][1]});
                walk(ends, rooms, nullptr);
                halls->to_stairs.resize(c.slots.size(), -1);
                for (int r = 0; r < m.rows; r++)
                    for (int col = 0; col < m.cols; col++) if (m.height[r][col] > s && !m.well_at(r, col)) halls->to_stairs[size_t(below[r][col])] = rooms[r][col];
                if (s) continue;
                std::pair<int, int> last[MAX_ROWS][MAX_COLS];
                walk({entrance}, rooms, last);
                std::pair<int, int> at = ends[0];
                for (const auto& e : ends) if (rooms[e.first][e.second] < rooms[at.first][at.second]) at = e;
                for (int n = rooms[at.first][at.second]; n >= 0; n--) {
                    halls->way_in.insert(halls->way_in.begin(), below[at.first][at.second]);
                    if (n) at = last[at.first][at.second];
                }
            }
        }

        // ELE-07: one lamp on every floor, so that no cable has to be longer than it is, and a few more.
        int add_lamps(Contract& c, Dice& dice) {
            std::vector<int> slabs;
            for (int i = 0; i < int(c.slots.size()); i++) if (is_slab(c.slots[size_t(i)].kind)) slabs.push_back(i);
            const auto take = [&](const std::vector<int>& from) {
                const int slab = from[size_t(dice.roll(int(from.size())))];
                add_lamp(c, slab);
                std::erase(slabs, slab);
            };
            for (int s = 0; s < c.storeys; s++) {
                std::vector<int> floor;
                for (int i : slabs) if (c.slots[size_t(i)].storey == s) floor.push_back(i);
                if (!floor.empty()) take(floor);
            }
            for (int more = dice.roll(int(c.category) + 2); more > 0 && !slabs.empty(); more--) take(slabs);
            return int(c.lamps.size());
        }

        // The same for houses with stairs inside: close to them on every floor, and on the long way there from the front door.
        int add_lamps(Contract& c, const Halls& halls, Dice& dice) {
            constexpr size_t FIRST = 3, NEXT = 8;         // rooms a cable gets from the mains, and from one lamp to another
            if (halls.way_in.size() > FIRST + 3)
                for (size_t i = FIRST; i + 3 < halls.way_in.size(); i += NEXT) add_lamp(c, halls.way_in[i]);
            std::vector<int> more;
            for (int s = 0; s < c.storeys; s++) {
                std::vector<int> close;
                for (size_t i = 0; i < c.slots.size(); i++) {
                    if (c.slots[i].storey != s || halls.to_stairs[i] < 0 || std::find(c.lamps.begin(), c.lamps.end(), int(i)) != c.lamps.end()) continue;
                    if (halls.to_stairs[i] <= 2) close.push_back(int(i));
                    else if (halls.to_stairs[i] <= 5) more.push_back(int(i));
                }
                if (close.empty()) continue;
                const size_t pick = size_t(dice.roll(int(close.size())));
                add_lamp(c, close[pick]);
                close.erase(close.begin() + long(pick));
                more.insert(more.end(), close.begin(), close.end());
            }
            for (int n = dice.roll(int(c.category) + 2); n > 0 && !more.empty(); n--) {
                const size_t pick = size_t(dice.roll(int(more.size())));
                add_lamp(c, more[pick]);
                more.erase(more.begin() + long(pick));
            }
            return int(c.lamps.size());
        }

        Contract generate(int id) {
            const Number number = number_of(id);
            const bool own = number.world;
            const int kind = number.category, place = number.place;
            Dice dice{scramble(uint32_t(id))};
            Contract c;
            c.category = Category(kind);
            c.number = 100 + dice.roll(900);
            c.land = Land(dice.roll(own ? int(Land::Bureau) : 3));
            const Theme& theme = THEMES[kind][place * 2 + dice.roll(2)];
            c.name = theme.name;
            c.order = theme.order;

            const std::vector<Size>& sizes = SIZES[kind];
            const int from = place * int(sizes.size()) / OFFERS, to = (place + 1) * int(sizes.size()) / OFFERS;
            const Size size = sizes[size_t(from + dice.roll(to - from))];
            const bool across = !own && !number.lamps && c.category == Category::Small && c.land == Land::Meadow && size.cols < 3 && dice.chance(25);
            c.site = across ? yard::DACHA : foundation_spot(c.land, size.cols, size.rows);
            c.closing = CLOSINGS[across ? 0 : 1 + dice.roll(int(std::size(CLOSINGS)) - 1)];

            if (own) {
                c.world = make_world(c.land, 1 + scramble(uint32_t(id)) % 0x7FFFFFFFu, size.cols, size.rows, c.category == Category::Gigantic ? Distance::Far : Distance::Any);
                c.site = c.world->site;
                if (c.world->away) c.closing = c.world->across ? CLOSINGS[0] : AWAY;
            }
            const bool away = own && c.world->away;

            Massing m;
            m.cols = size.cols;
            m.rows = size.rows;
            for (int r = 0; r < m.rows; r++) for (int col = 0; col < m.cols; col++) m.height[r][col] = size.storeys;
            m.start[0] = dice.roll(m.rows);                       // where the scaffold stands (ASM-09), unless there are stairs inside
            m.start[1] = m.cols - 1;
            const float scaffold = (float(m.start[0]) - float(m.rows - 1) / 2) * PANEL_PITCH;
            if (number.indoors && size.storeys > 1 && m.rows * m.cols > 2) {
                m.start[0] = m.start[1] = -1;
                place_wells(m, dice, size.storeys);
            }
            if (c.category != Category::Small) carve(m, dice, size.storeys, dice.roll(m.rows * m.cols));
            Halls halls;
            raise(c, m, dice, theme.style, size.storeys, number.indoors, &halls);
            c.rooms = size.cols;
            c.stairs = scaffold;
            if (size.rows > 1 || size.cols > 3)
                for (int r = 0; r < m.rows; r++)
                    for (int col = 0; col < m.cols; col++)
                        if (m.height[r][col]) c.pads.push_back(c.site + glm::vec3((float(col) - float(m.cols - 1) / 2) * PANEL_PITCH, 0, (float(r) - float(m.rows - 1) / 2) * PANEL_PITCH));

            // CON-10: work, height, and what makes it harder. Whole numbers, so that every machine agrees.
            const int panels = int(c.slots.size()), hurry = 85 + 5 * dice.roll(8), strict = 5 * dice.roll(4), quality = 30 + 10 * std::min(kind, 2) + (kind > 2 ? 5 : 0) + strict;
            int work = 0;
            for (const Slot& slot : c.slots) work += PAY_PANEL * (100 + PAY_STOREY * slot.storey) / 100;
            const int demand = 100 + (c.land == Land::Tundra ? 8 : c.land == Land::Steppe ? 4 : c.land == Land::City ? 6 : c.land == Land::Bog ? 10 : 0) + (strict - 5) * 3 / 5 + (100 - hurry) * 4 / 5;
            c.base_pay = (work / 100 * demand + (across ? PAY_ACROSS : away ? PAY_FAR : 0) + 50) / 100 * 100;
            c.deadline = 60.0f * float(((PLAN_SECONDS + PANEL_SECONDS * panels + (across ? ACROSS_SECONDS : away ? FAR_SECONDS : 0)) * hurry / 100 + 30) / 60);
            c.min_quality = float(quality) / 100.0f;
            if (number.lamps && !(own && c.world->across)) {
                const int lamps = m.wells.empty() ? add_lamps(c, dice) : add_lamps(c, halls, dice);
                c.base_pay += PAY_LAMP * lamps;
                c.deadline += float(60 * ((LAMP_SECONDS * lamps + 59) / 60));
            }
            c.molds = molds_for(c.category);
            return c;
        }
    }

    namespace {
        // A contract written by hand, building and all, in a world made for it.
        Contract move_to(Contract c, uint32_t seed) {
            const Distance distance = c.site == yard::DACHA ? Distance::Across : c.category == Category::Holiday ? Distance::Near : Distance::Any;
            c.world = make_world(c.land, seed, c.rooms, 1, distance);
            for (Slot& slot : c.slots) slot.pos += c.world->site - c.site;
            c.site = c.world->site;
            if (c.world->away && distance != Distance::Across) {
                c.closing = c.world->across ? CLOSINGS[0] : AWAY;
                c.base_pay += PAY_FAR;
                c.deadline += float(FAR_SECONDS);
            }
            return c;
        }
    }

    bool is_generated(int id) { return id >= GENERATED && (number_of(id).indoors ? number_of(id).category > 0 : number_of(id).category < 3); }
    int by_hand(int id) {
        const int place = id >= GENERATED ? -1 : id >= MOVED ? id >> MOVED_BITS & 31 : id;
        return place < int(contracts().size()) ? place : -1;
    }
    int in_a_world(int place, uint32_t seed) { return MOVED | place << MOVED_BITS | int(seed & ((1u << MOVED_BITS) - 1)); }
    bool contract_exists(int id) { return is_generated(id) || (id >= 0 && by_hand(id) >= 0); }

    const Contract& contract_at(int id) {
        if (!contract_exists(id)) return contracts()[size_t(std::clamp(id, 0, int(contracts().size()) - 1))];
        if (id < MOVED) return contracts()[size_t(id)];
        static std::unordered_map<int, std::unique_ptr<const Contract>> known;      // references stay good
        std::unique_ptr<const Contract>& c = known[id];
        if (!c) c = std::make_unique<const Contract>(is_generated(id) ? generate(id) : move_to(contracts()[size_t(by_hand(id))], 1 + scramble(uint32_t(id)) % 0x7FFFFFFFu));
        return *c;
    }

    namespace {
        uint32_t hash_of(uint32_t board, Category category, int place) { return scramble(scramble(board) + uint32_t(category) * 16u + uint32_t(place)); }
    }
    // ELE-07: every second one wants lamps.
    int old_offer(uint32_t board, Category category, int place, bool own) {
        const uint32_t hash = hash_of(board, category, place);
        return make_number(own, hash >> 31, category, place, hash);
    }
    int offer(uint32_t board, Category category, int place) {
        const uint32_t hash = hash_of(board, category, place);
        return category == Category::Small ? make_number(true, hash >> 31, category, place, hash) : make_indoors(hash >> 31, category, place, hash);
    }

    uint32_t next_board(uint32_t board) {
        const uint32_t next = scramble(board);
        return next ? next : 1;                               // 0 stands for "none yet"
    }

    std::vector<int> offers_in(const Ledger& book, Category category) {
        std::vector<int> out;
        if (category < Category::Holiday) for (int i = 0; i < OFFERS; i++) out.push_back(offer(book.board, category, i));
        for (int id : contracts_in(category)) out.push_back(in_a_world(id, scramble(scramble(book.board) + 64u + uint32_t(id))));
        return out;
    }

    std::vector<const char*> order_texts() {
        std::vector<const char*> out(std::begin(CLOSINGS), std::end(CLOSINGS));
        out.push_back(AWAY);
        for (const auto& category : THEMES) for (const Theme& t : category) { out.push_back(t.name); out.push_back(t.order); }
        return out;
    }
}
