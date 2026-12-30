// CON: the orders of the Ministry and the plans that belong to them.
#include <algorithm>
#include <cmath>

#include <glm/gtc/constants.hpp>

#include "rules.hpp"

namespace rats {
    using namespace tune;

    namespace {
        constexpr float PITCH = PANEL_PITCH;                  // distance between room centres
        constexpr float SIDE = glm::half_pi<float>();

        // Rooms first..last of a row of `total`, sharing the walls between them, one slab on each.
        // tall: rats climb the scaffold at the east end and walk through, so those walls have doors.
        std::vector<int> add_floor(Contract& c, int storey, int total, int first, int last, bool tall, const std::vector<int>& below) {
            const float h = PITCH / 2;
            const auto x = [&](int room) { return (float(room) - float(total - 1) / 2.0f) * PITCH; };
            std::vector<int> north, south, cross, roofs;
            for (int r = first; r <= last; r++) north.push_back(add_slot(c, Kind::PanelWindow, x(r), -h, 0, storey, below));
            for (int r = first; r <= last; r++) south.push_back(add_slot(c, storey ? Kind::PanelWindow : Kind::PanelDoor, x(r), h, 0, storey, below));
            for (int r = first; r <= last + 1; r++)
                cross.push_back(add_slot(c, tall && r > first ? Kind::PanelDoor : Kind::PanelWall, x(r) - h, 0, SIDE, storey, below));
            for (int r = first; r <= last; r++) {
                const size_t k = size_t(r - first);
                roofs.push_back(add_slot(c, Kind::PanelSlab, x(r), 0, 0, storey, {north[k], south[k], cross[k], cross[k + 1]}));
            }
            return roofs;
        }

        void add_block(Contract& c, int storeys, int rooms) {
            std::vector<int> roofs;
            for (int s = 0; s < storeys; s++) roofs = add_floor(c, s, rooms, 0, rooms - 1, storeys > 1, roofs);
            c.rooms = rooms;
        }

        // One room; the walls clockwise from the north.
        void add_room(Contract& c, Kind north, Kind east, Kind south, Kind west) {
            const float h = PITCH / 2;
            const int n = add_slot(c, north, 0, -h, 0, 0), s = add_slot(c, south, 0, h, 0, 0);
            const int w = add_slot(c, west, -h, 0, SIDE, 0), e = add_slot(c, east, h, 0, SIDE, 0);
            add_slot(c, Kind::PanelSlab, 0, 0, 0, 0, {n, s, w, e});
        }

        // One under every ceiling.
        void add_lamps(Contract& c) {
            for (int i = 0; i < int(c.slots.size()); i++) if (c.slots[size_t(i)].kind == Kind::PanelSlab) add_lamp(c, i);
        }

        Contract order(const char* name, const char* telegram, Category category, Land land, float minutes, float quality, int pay, glm::vec3 site) {
            Contract c;
            c.name = name;
            c.order = telegram;
            c.category = category;
            c.land = land;
            c.deadline = minutes * 60.0f;
            c.min_quality = quality;
            c.base_pay = pay;
            c.site = site;
            c.molds = molds_for(category);
            return c;
        }

        // The index is the contract's number on the wire and in the ledger: only ever add at the end.
        std::vector<Contract> make_contracts() {
            const glm::vec3 meadow = yard::FOUNDATION, tundra{-8.0f, 0.0f, 0.0f}, steppe{0.0f, 0.0f, 8.0f};
            constexpr float h = PITCH / 2;
            std::vector<Contract> list;

            Contract shelter = order("Norm No. 1: The Bus Shelter of the People",
                "COMRADES WAIT IN RAIN. BUILD SHELTER. THREE WALLS, ONE ROOF.",
                Category::Small, Land::Meadow, 10, 0.30f, 800, meadow);
            {
                const int back = add_slot(shelter, Kind::PanelWall, 0, -h, 0, 0);
                const int left = add_slot(shelter, Kind::PanelWall, -h, 0, SIDE, 0);
                const int right = add_slot(shelter, Kind::PanelWall, h, 0, SIDE, 0);
                add_slot(shelter, Kind::PanelSlab, 0, 0, 0, 0, {back, left, right});
            }
            list.push_back(shelter);

            Contract bulb = order("Housing Unit \"Little Bulb\"",
                "FAMILY OF SIX DELIGHTED TO RECEIVE ONE ROOM. INCLUDE DOOR. WINDOW ALSO.",
                Category::Small, Land::Meadow, 14, 0.40f, 1500, meadow);
            add_room(bulb, Kind::PanelWindow, Kind::PanelWall, Kind::PanelDoor, Kind::PanelWall);
            list.push_back(bulb);

            Contract stair = order("Communal Stairwell Block A",
                "STAIRS NOT YET APPROVED. BUILD TWO ROOMS ANYWAY. ONIONS MUST STAY DRY.",
                Category::Medium, Land::Meadow, 20, 0.50f, 2800, meadow);
            add_block(stair, 1, 2);
            list.push_back(stair);

            Contract plan = order("Five-Year Plan in One Afternoon",
                "TWO FLOORS. FOUR ROOMS. MINISTER VISITS AT SUPPER. NO EXCUSES.",
                Category::Medium, Land::Meadow, 30, 0.55f, 6000, meadow);
            add_block(plan, 2, 2);
            list.push_back(plan);

            Contract dacha = order("Dacha for the Deputy Onion",
                "DEPUTY REQUIRES PEACE AND QUIET. PLOT IS ACROSS THE RIVER. ROOF BY SUNSET. BRING THE CRANE.",
                Category::Small, Land::Meadow, 30, 0.45f, 5000, yard::DACHA);
            add_room(dacha, Kind::PanelWindow, Kind::PanelWall, Kind::PanelDoor, Kind::PanelWindow);
            list.push_back(dacha);

            Contract freeplay = order("Free Yard", "NO ORDERS TODAY. THE MINISTRY IS ON HOLIDAY. BUILD WHAT YOU LIKE.",
                Category::Holiday, Land::Meadow, 0, 0.0f, 0, meadow);
            add_block(freeplay, 2, 2);
            add_lamps(freeplay);
            list.push_back(freeplay);

            Contract warming = order("Warming Hut No. 7",
                "METEOROLOGIST REPORTS IT IS COLD. MINISTRY CONFIRMS. BUILD HIM A ROOM.",
                Category::Small, Land::Tundra, 14, 0.40f, 1800, tundra);
            add_room(warming, Kind::PanelWall, Kind::PanelWindow, Kind::PanelDoor, Kind::PanelWall);
            list.push_back(warming);

            Contract nowhere = order("Bus Stop Where No Bus Goes",
                "ROAD ARRIVES NEXT DECADE. PASSENGERS ALREADY QUEUEING. BUILD WIDE SHELTER.",
                Category::Small, Land::Steppe, 16, 0.40f, 2000, steppe);
            {
                const int b0 = add_slot(nowhere, Kind::PanelWall, -h, -h, 0, 0), b1 = add_slot(nowhere, Kind::PanelWindow, h, -h, 0, 0);
                const int w = add_slot(nowhere, Kind::PanelWall, -PITCH, 0, SIDE, 0);
                const int m = add_slot(nowhere, Kind::PanelDoor, 0, 0, SIDE, 0);
                const int e = add_slot(nowhere, Kind::PanelWall, PITCH, 0, SIDE, 0);
                add_slot(nowhere, Kind::PanelSlab, -h, 0, 0, 0, {b0, w, m});
                add_slot(nowhere, Kind::PanelSlab, h, 0, 0, 0, {b1, m, e});
            }
            list.push_back(nowhere);

            Contract polar = order("Polar Station Onion-4",
                "THREE ROOMS BELOW. ONE ROOM ABOVE FOR LOOKING AT SNOW. SNOW WILL BE PROVIDED.",
                Category::Medium, Land::Tundra, 32, 0.50f, 6500, tundra);
            {
                const std::vector<int> roofs = add_floor(polar, 0, 3, 0, 2, true, {});
                add_floor(polar, 1, 3, 2, 2, true, {roofs[2]});
                polar.rooms = 3;
            }
            list.push_back(polar);

            Contract canteen = order("Canteen of the Cosmonaut Onions",
                "COSMONAUTS LAND HUNGRY. THREE ROOMS, ONE KITCHEN. SOUP IS ONION.",
                Category::Medium, Land::Steppe, 26, 0.50f, 4200, steppe);
            add_block(canteen, 1, 3);
            list.push_back(canteen);

            Contract block = order("Microdistrict Block K-4",
                "FOUR FLOORS. EIGHT FLATS. EIGHTY FAMILIES ALREADY HAVE THE KEYS. HURRY.",
                Category::Large, Land::Meadow, 60, 0.50f, 16000, meadow);
            add_block(block, 4, 2);
            list.push_back(block);

            Contract thousand = order("House of a Thousand Onions",
                "FIVE FLOORS IN THE STEPPE. VISIBLE FROM SPACE IF SPACE LOOKS CLOSELY.",
                Category::Large, Land::Steppe, 75, 0.55f, 22000, steppe);
            add_block(thousand, 5, 2);
            list.push_back(thousand);

            Contract colossus = order("The Northern Colossus",
                "FIVE FLOORS, FIFTEEN ROOMS. BEARS HAVE BEEN INFORMED. HISTORY IS WATCHING. BRING GLOVES.",
                Category::Large, Land::Tundra, 100, 0.55f, 34000, tundra);
            add_block(colossus, 5, 3);
            list.push_back(colossus);

            Contract depot = order("Onion Depot No. 3",
                "ONIONS PREFER THE DARK. NO WINDOWS. WALLS MAY BE CAST IN ONE PIECE. BRING THE WIDE MOLD.",
                Category::Medium, Land::Meadow, 18, 0.45f, 3400, meadow);
            {
                const int n0 = add_slot(depot, Kind::PanelWall, -h, -h, 0, 0), n1 = add_slot(depot, Kind::PanelWall, h, -h, 0, 0);
                const int s0 = add_slot(depot, Kind::PanelDoor, -h, h, 0, 0), s1 = add_slot(depot, Kind::PanelDoor, h, h, 0, 0);
                const int w = add_slot(depot, Kind::PanelWall, -PITCH, 0, SIDE, 0);
                const int m = add_slot(depot, Kind::PanelDoor, 0, 0, SIDE, 0);
                const int e = add_slot(depot, Kind::PanelWall, PITCH, 0, SIDE, 0);
                add_slot(depot, Kind::PanelSlab, -h, 0, 0, 0, {n0, s0, w, m});
                add_slot(depot, Kind::PanelSlab, h, 0, 0, 0, {n1, s1, m, e});
                depot.rooms = 2;
            }
            list.push_back(depot);

            Contract reading = order("Reading Room for the Night Shift",
                "NIGHT SHIFT READS NEWSPAPER IN THE DARK. RESULTS WERE POOR. BUILD ROOM. HANG LAMP. SWITCH IT ON.",
                Category::Small, Land::Meadow, 17, 0.40f, 1900, meadow);
            add_room(reading, Kind::PanelWall, Kind::PanelWindow, Kind::PanelDoor, Kind::PanelWall);
            add_lamps(reading);
            list.push_back(reading);

            Contract station = order("Substation \"Eternal Onion\"",
                "STATION SUPPLIES WHOLE DISTRICT WITH LIGHT. HAS NONE ITSELF. FOUR ROOMS, FOUR LAMPS. DO NOT LICK CABLES.",
                Category::Medium, Land::Steppe, 36, 0.50f, 7200, steppe);
            add_block(station, 2, 2);
            add_lamps(station);
            list.push_back(station);

            Contract indoors = order("Communal Stairwell Block B",
                "STAIRS APPROVED AT LAST. BUILD THEM INSIDE. SCAFFOLD HAS ALREADY BEEN SOLD.",
                Category::Medium, Land::Meadow, 34, 0.50f, 6800, meadow);
            {
                std::vector<int> below;                              // a room in the west, the stairwell (ASM-14) in the east
                for (int s = 0; s < 2; s++) {
                    const int n0 = add_slot(indoors, Kind::PanelWindow, -h, -h, 0, s, below), n1 = add_slot(indoors, Kind::PanelWall, h, -h, 0, s, below);
                    const int s0 = add_slot(indoors, s ? Kind::PanelWindow : Kind::PanelDoor, -h, h, 0, s, below), s1 = add_slot(indoors, Kind::PanelWall, h, h, 0, s, below);
                    const int w = add_slot(indoors, Kind::PanelWall, -PITCH, 0, SIDE, s, below);
                    const int m = add_slot(indoors, Kind::PanelDoor, 0, 0, SIDE, s, below);
                    const int e = add_slot(indoors, Kind::PanelWindow, PITCH, 0, SIDE, s, below);
                    if (s) {
                        add_slot(indoors, Kind::PanelSlab, -h, 0, 0, s, {n0, s0, w, m});
                        add_slot(indoors, Kind::PanelSlab, h, 0, 0, s, {n1, s1, m, e});
                        break;
                    }
                    const int stairs = add_slot(indoors, Kind::PanelStairs, h, 0, SIDE, s);       // its front faces the room
                    below = {add_slot(indoors, Kind::PanelSlab, -h, 0, 0, s, {n0, s0, w, m})};
                    below.push_back(add_slot(indoors, Kind::PanelWell, h, 0, SIDE, s, {n1, s1, m, e, stairs}));
                }
                indoors.rooms = 2;
            }
            list.push_back(indoors);
            return list;
        }
    }

    void add_lamp(Contract& c, int slab) {
        if (c.lamps.size() < size_t(MAX_LAMPS)) c.lamps.push_back(slab);
    }

    int add_slot(Contract& c, Kind kind, float x, float z, float yaw, int storey, std::vector<int> supports) {
        const float base = c.site.y + yard::FOUNDATION_TOP + float(storey) * STOREY;
        const float y = is_slab(kind) ? base + PANEL_H + SLAB_T / 2 : base + (kind == Kind::PanelStairs ? STAIRS_MIDDLE : PANEL_H / 2);
        c.slots.push_back({kind, {c.site.x + x, y, c.site.z + z}, yaw, storey, std::move(supports)});
        c.storeys = std::max(c.storeys, storey + 1);
        return int(c.slots.size()) - 1;
    }

    int molds_for(Category category) { return category == Category::Small ? 2 : category == Category::Medium ? 3 : 4; }

    const std::vector<Contract>& contracts() {
        static const std::vector<Contract> list = make_contracts();
        return list;
    }

    std::vector<int> contracts_in(Category category) {
        std::vector<int> out;
        for (size_t i = 0; i < contracts().size(); i++)
            if (contracts()[i].category == category) out.push_back(int(i));
        return out;
    }

    const char* category_name(Category c) {
        static const char* const names[] = {"small", "medium", "large", "gigantic", "holiday"};
        return names[int(c)];
    }

    const char* foundation_model(const Contract& c) { return c.rooms > 2 ? "foundation_long" : "foundation"; }

    bool has_stairs(const Contract& c) {
        return std::any_of(c.slots.begin(), c.slots.end(), [](const Slot& slot) { return slot.kind == Kind::PanelStairs; });
    }

    float arm_needed(const Contract& c) {
        float north = 1e9f, south = -1e9f, most = 0.0f;
        for (const Slot& a : c.slots) { north = std::min(north, a.pos.z); south = std::max(south, a.pos.z); }
        for (const Slot& a : c.slots) {
            const float up = a.pos.y - c.site.y + 2.4f - BOOM_PIVOT.y, out = std::min(a.pos.z - north, south - a.pos.z) + 3.0f;
            most = std::max(most, std::sqrt(up * up + out * out));
        }
        return most;
    }

    std::vector<glm::vec3> scaffold_modules(const Contract& c) {
        std::vector<glm::vec3> out;
        if (has_stairs(c)) return out;
        const float x = c.site.x + float(c.rooms) * PITCH / 2 + PANEL_T / 2 + SCAFFOLD_GAP;
        for (int s = 0; s + 1 < c.storeys; s++) out.push_back({x, c.site.y + yard::FOUNDATION_TOP + float(s) * STOREY, c.site.z + c.stairs});
        return out;
    }

    bool slot_open(const Contract& c, const std::vector<SlotState>& slots, int index) {
        if (index < 0 || index >= int(c.slots.size()) || size_t(index) >= slots.size()) return false;
        for (int s : c.slots[size_t(index)].supports)
            if (!slots[size_t(s)].prop) return false;
        return true;
    }

    Seat seat_of(const Contract& c, int slot, int second) {
        const Slot& at = c.slots[size_t(slot)];
        Seat out{at.pos, yaw_quat(at.yaw)};
        if (second < 0) return out;
        const glm::vec3 to = c.slots[size_t(second)].pos - at.pos;
        out.pos += to * 0.5f;
        if (std::fabs(glm::dot(glm::normalize(to), out.rot * glm::vec3(1, 0, 0))) < 0.5f) out.rot = yaw_quat(at.yaw + glm::half_pi<float>());
        return out;
    }

    int next_slot(const Contract& c, int index, glm::vec3 along) {
        const Slot& from = c.slots[size_t(index)];
        for (int i = 0; i < int(c.slots.size()); i++) {
            const Slot& to = c.slots[size_t(i)];
            if (to.kind == from.kind && std::fabs(to.yaw - from.yaw) < 0.01f && glm::distance(to.pos, from.pos + along * PANEL_PITCH) < 0.05f) return i;
        }
        return -1;
    }

    std::vector<int> carriers(const Contract& c, int index) {
        const Slot& slot = c.slots[size_t(index)];
        std::vector<int> out;
        for (int s : slot.supports) {
            if (slot.kind == Kind::PanelWell && c.slots[size_t(s)].kind == Kind::PanelStairs) continue;      // they stand below it, but carry nothing
            const glm::vec3 d = glm::abs(c.slots[size_t(s)].pos - slot.pos);
            if (std::max(d.x, d.z) < PITCH * 0.75f) out.push_back(s);      // walls wait for the whole floor, but stand on one or two slabs
        }
        return out;
    }

    bool slot_stands(const Contract& c, const std::vector<SlotState>& slots, int index) {
        // stairs cannot be put in from above any more once a stairwell is there: without them it has to go as well
        if (c.slots[size_t(index)].kind == Kind::PanelWell)
            for (int s : c.slots[size_t(index)].supports)
                if (c.slots[size_t(s)].kind == Kind::PanelStairs && !slots[size_t(s)].prop) return false;
        std::vector<int> on = carriers(c, index);
        // a wide part stands on whatever is below either half
        for (int i = 0; i < int(c.slots.size()); i++)
            if (i != index && slots[size_t(index)].prop && slots[size_t(i)].prop == slots[size_t(index)].prop)
                for (int k : carriers(c, i))
                    if (std::find(on.begin(), on.end(), k) == on.end()) on.push_back(k);
        size_t left = 0;
        for (int s : on) left += slots[size_t(s)].prop != 0;
        // a slab needs more than half of its walls, a wall any slab at all
        return on.empty() || (is_slab(c.slots[size_t(index)].kind) ? left * 2 > on.size() : left > 0);
    }
}
