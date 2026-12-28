#pragma once
// Pure functions over the game state plus the static data of the yard. Used by the host's simulation
// and by clients (prompts, ghosts, prediction), so both always agree.
#include <string>
#include <vector>

#include <spaghetti/physics.hpp>

#include "state.hpp"

namespace rats {
    namespace physics = spaghetti::physics;

    // --- the yard ---------------------------------------------------------------------------------
    namespace yard {
        inline const glm::vec3 CEMENT{-13.0f, 0.0f, -5.0f};
        inline const glm::vec3 SAND{-14.0f, 0.0f, 0.0f};
        inline const glm::vec3 GRAVEL{-13.0f, 0.0f, 5.0f};
        inline const glm::vec3 REBAR{-7.0f, 0.0f, -7.0f};
        inline const glm::vec3 TAP{-9.0f, 0.0f, 7.0f};
        inline const glm::vec3 BUCKETS{-6.0f, 0.0f, 5.5f};
        inline const glm::vec3 MIXER{-8.0f, 0.0f, 0.0f};
        inline const glm::vec3 SPOUT{-8.0f, 0.0f, -1.3f};
        inline const glm::vec3 LEVER{-7.0f, 0.0f, -0.9f};
        inline const glm::vec3 CRANK{-6.9f, 0.0f, 0.5f};
        inline const glm::vec3 MOLD[2] = {{-1.8f, 0.0f, -4.0f}, {-1.8f, 0.0f, 4.0f}};
        inline const glm::vec3 MOLD_PANEL[2] = {{-3.7f, 0.0f, -4.0f}, {-3.7f, 0.0f, 4.0f}};   // selector / demold
        inline const glm::vec3 VALVE[2] = {{-2.7f, 0.0f, -6.1f}, {-2.7f, 0.0f, 6.1f}};
        inline const glm::vec3 FOUNDATION{6.5f, 0.0f, 0.0f};
        constexpr float FOUNDATION_TOP = 0.2f;
        inline const glm::vec3 CRANE{5.0f, 0.0f, 0.0f};      // centre of the gantry runway
        constexpr float CRANE_HALF_X = 5.7f, CRANE_HALF_Z = 5.6f;
        inline const glm::vec3 CONSOLE{3.0f, 0.0f, 7.4f};
        inline const glm::vec3 SCRAP{2.0f, 0.0f, 11.0f};
        inline const glm::vec3 HUT{-12.0f, 0.0f, 13.0f};
        inline const glm::vec3 TROWELS{3.5f, 0.0f, 5.0f};
        inline const glm::vec3 SPAWN{-4.0f, 0.5f, 9.5f};
    }

    // Body user value of things a camera must not look through.
    constexpr uint32_t STATIC_USER = 1;
    // Camera pitch at which carried things are held level (the default view looks slightly down).
    constexpr float LEVEL_PITCH = -0.35f;

    // Static collision of the yard. The same call builds the host world and a client's prediction world.
    void build_level(physics::World* w);

    // --- things -----------------------------------------------------------------------------------
    std::vector<physics::BoxPart> prop_shape(Kind k);
    float prop_mass(Kind k, Content c);
    glm::vec3 prop_half_extents(Kind k);
    const char* kind_name(Kind k);
    // Point of the thing's bounding box closest to p (world space).
    glm::vec3 closest_point(const Prop& prop, glm::vec3 p);

    glm::vec3 forward_of(float yaw);
    glm::quat yaw_quat(float yaw);      // turns local -Z to forward_of(yaw)

    // --- building plans ---------------------------------------------------------------------------
    struct Slot {
        Kind kind;
        glm::vec3 pos;
        float yaw;                  // radians: 0 or half pi
        int storey;
        std::vector<int> supports;  // slots that must be filled first
    };

    struct Contract {
        const char* name;
        const char* order;          // the Ministry's telegram
        float deadline;             // seconds, 0 = none
        float min_quality;
        int base_pay;
        std::vector<Slot> slots;
    };

    const std::vector<Contract>& contracts();
    bool slot_open(const Contract& c, const std::vector<SlotState>& slots, int index);
    // Index of the open, empty slot this panel is close enough to snap into, or -1.
    int snap_slot(const GameState& s, const Prop& panel);
    void score(const Contract& c, ContractState* state);

    // --- interaction ------------------------------------------------------------------------------
    enum class Act : uint8_t {
        None, TakeCement, TakeSand, TakeGravel, TakeRebar, FillWater, StartMixer, Crank, FillConcrete,
        MoldType, Demold, Steam, UseCrane, Mortar
    };

    struct Interaction {
        Act act = Act::None;
        int index = 0;              // mold or slot number
    };

    Interaction find_interaction(const GameState& s, int player);
    uint16_t find_grab_target(const GameState& s, int player);
    std::string interaction_prompt(const GameState& s, const Interaction& i);

    // --- movement (shared with client-side prediction) --------------------------------------------
    struct RatMotion {
        float vel_y = 0.0f;
    };
    // Moves the character one fixed step and returns true when it landed on something this step.
    bool rat_move(physics::World* w, physics::Character* c, RatMotion* m, const PlayerInput& in,
                  bool frozen, float speed_factor, float dt, uint32_t ignore_body, glm::vec3* out_vel);
}
