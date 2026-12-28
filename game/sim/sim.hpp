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
    };

    struct PlayerRuntime {
        physics::Character character{};
        RatMotion motion;
        PlayerInput input;
        uint8_t seen[PressCount] = {};
        glm::vec3 grip{0.0f};       // grab point in the held thing's local space
        int turn = 0;               // quarter turns of the held thing
    };

    struct Sim {
        physics::World world{};
        GameState state;
        std::unordered_map<uint16_t, Body> bodies;
        PlayerRuntime players[tune::MAX_PLAYERS];
        uint16_t next_id = 1;
    };

    bool sim_create(Sim* sim, int contract);
    void sim_destroy(Sim* sim);
    int  sim_add_player(Sim* sim, const char* name);          // -1 when the yard is full
    void sim_remove_player(Sim* sim, int player);
    void sim_set_input(Sim* sim, int player, const PlayerInput& in);
    void sim_step(Sim* sim);                                  // one physics::DPTS

    // Building blocks, also used by the tests to set up situations.
    uint16_t sim_spawn_prop(Sim* sim, Kind kind, glm::vec3 pos, glm::quat rot = glm::quat(1, 0, 0, 0));
    void sim_move_prop(Sim* sim, uint16_t id, glm::vec3 pos, glm::quat rot = glm::quat(1, 0, 0, 0));
    void sim_remove_prop(Sim* sim, uint16_t id);
    void sim_teleport_player(Sim* sim, int player, glm::vec3 pos, float yaw = 0.0f);
    bool sim_place_panel(Sim* sim, uint16_t id, int slot);    // seats a panel; false if the slot is taken
}
