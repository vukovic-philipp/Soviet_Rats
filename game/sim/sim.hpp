#pragma once
// The authoritative simulation. No window, no GPU, no audio (INV-1); deterministic step length (INV-3).
#include <unordered_map>

#include "rules.hpp"

namespace rats {
    struct Body {
        uint32_t handle = physics::INVALID_BODY;
        float mass = 1.0f;
        glm::vec3 home{0.0f};       // where tools reappear
        uint8_t thrown_by = NOBODY;
        float thrown_time = 0.0f;
        bool fallen = false;        // knocked out of a building: no slot takes it before somebody has held it again
    };

    struct PlayerRuntime {
        float smoked = 0.0f;        // SIT-03: cigarettes it has not got over yet
        physics::Character character{};
        RatMotion motion;
        PlayerInput input;
        uint8_t seen[PressCount] = {};
        glm::vec3 grip{0.0f};       // grab point in the held thing's local space
        float hold = 1.0f;          // distance from the eyes to the paws
        float arm = 1.0f;           // lamps and plugs: how much of that, less while they are caught behind something
        float slip = 0.0f;          // seconds the thing has been out of reach
        float flung = 0.0f;         // seconds until the next dollop can fly
        glm::quat pose{1.0f, 0.0f, 0.0f, 0.0f};   // how the thing would like to sit, relative to the rat's yaw
        int nav_x = 0, nav_y = 0;   // at the computer: where the stick points
    };

    struct HoistRuntime {
        glm::vec3 grip{0.0f};       // hooking point in the load's local space
        glm::vec3 hook_vel{0.0f};   // of the empty hook
        glm::vec3 last_tip{0.0f};
    };

    struct VehicleRuntime {
        physics::Vehicle body;
        float throttle = 0.0f, turn = 0.0f, brake = 1.0f;
        float lost = 0.0f;          // seconds under water or upside down
        float pour = 0.0f;          // time until the next bucket's worth leaves the chute
        uint32_t scoop = physics::INVALID_BODY;   // the digger's bucket: a kinematic body that shoves things
        glm::vec3 scoop_vel{0.0f};
        float slew = 0.0f;          // crane: current turning speed of the boom
        HoistRuntime hoist;
    };

    struct Sim {
        physics::World world{};
        GameState state;
        std::unordered_map<uint16_t, Body> bodies;
        PlayerRuntime players[tune::MAX_PLAYERS];
        VehicleRuntime vehicles[tune::VEHICLES];
        uint16_t next_id = 1;
        float clock = 0.0f;                     // part of a second a long contract has not counted yet
    };

    bool sim_create(Sim* sim, int level, const Loadout& loadout = Loadout{});      // a contract's site, or BUREAU
    void sim_destroy(Sim* sim);
    // CON-08: everybody moves to another level. Players, ledger and packing list stay, everything else starts afresh.
    bool sim_load(Sim* sim, int level);
    int  sim_add_player(Sim* sim, const char* name);          // -1 when the yard is full
    void sim_remove_player(Sim* sim, int player);
    void sim_set_input(Sim* sim, int player, const PlayerInput& in);
    void sim_step(Sim* sim);                                  // one physics::DPTS

    // Building blocks, also used by the tests to set up situations.
    uint16_t sim_spawn_prop(Sim* sim, Kind kind, glm::vec3 pos, glm::quat rot = glm::quat(1, 0, 0, 0));
    void sim_move_prop(Sim* sim, uint16_t id, glm::vec3 pos, glm::quat rot = glm::quat(1, 0, 0, 0));
    void sim_remove_prop(Sim* sim, uint16_t id);
    void sim_teleport_player(Sim* sim, int player, glm::vec3 pos, float yaw = 0.0f);
    // Seats a panel; false if the slot is taken. A wide one also needs the slot next to it (or `second`).
    bool sim_place_panel(Sim* sim, uint16_t id, int slot, int second = -1);
}
