#pragma once
// Pure functions over the game state plus the static data of the yard. Used by the host's simulation
// and by clients (prompts, ghosts, prediction), so both always agree.
#include <string>
#include <vector>

#include <spaghetti/physics.hpp>

#include "state.hpp"
#include "terrain.hpp"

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
        constexpr float CRANE_MIN_X = -2.1f, CRANE_MAX_X = 10.7f, CRANE_HALF_Z = 5.6f;
        inline const glm::vec3 CONSOLE{3.0f, 0.0f, 7.4f};
        inline const glm::vec3 SCRAP{2.0f, 0.0f, 11.0f};
        inline const glm::vec3 HUT{-12.0f, 0.0f, 13.0f};
        inline const glm::vec3 TROWELS{3.5f, 0.0f, 5.0f};
        inline const glm::vec3 SPAWN{-4.0f, 0.5f, 9.5f};
        inline const glm::vec3 DACHA{64.0f, 2.0f, -14.0f};     // building plot across the river
        inline const glm::vec3 PARKING[tune::VEHICLES] = {{8.0f, 0.0f, -9.5f}, {1.0f, 0.0f, -13.0f}, {-7.0f, 0.0f, -16.0f}};
        constexpr float PARKING_YAW = 1.5708f;                 // facing east
    }

    constexpr uint32_t STATIC_USER = 1;   // body user value of everything that never moves

    // Piles a digger can fill its bucket from.
    struct Heap { glm::vec3 pos; Kind kind; };
    inline const Heap HEAPS[] = {{yard::SAND, Kind::Sand}, {yard::GRAVEL, Kind::Gravel},
                                 {{78.0f, 0.0f, 6.0f}, Kind::Sand}, {{78.0f, 0.0f, 18.0f}, Kind::Gravel}};

    // Static collision of the yard. The same call builds the host world and a client's prediction world.
    void build_level(physics::World* w);

    // --- things -----------------------------------------------------------------------------------
    std::vector<physics::BoxPart> prop_shape(Kind k);
    float prop_mass(Kind k, Content c);
    glm::vec3 prop_half_extents(Kind k);
    const char* kind_name(Kind k);
    // Point of the thing closest to p (world space). Openings in panels are open.
    glm::vec3 closest_point(const Prop& prop, glm::vec3 p);

    glm::vec3 forward_of(float yaw);
    glm::quat yaw_quat(float yaw);      // turns local -Z to forward_of(yaw)
    glm::vec3 look_dir(float yaw, float pitch);
    glm::vec3 eye_of(const Player& p);

    // --- vehicles ---------------------------------------------------------------------------------
    // Body origin: on the ground between the wheels. Forward is local -Z.
    const char* vehicle_name(int vehicle);
    std::vector<physics::BoxPart> vehicle_shape(int vehicle);
    std::vector<physics::WheelDesc> vehicle_wheels(int vehicle);
    glm::vec3 vehicle_eye(const GameState& s, int vehicle);      // the driver's eyes
    glm::vec3 vehicle_closest(const Vehicle& v, int vehicle, glm::vec3 p);
    glm::vec3 boom_tip(const Vehicle& v);                        // mobile crane
    glm::vec3 chute_tip(const Vehicle& v);                       // cement truck
    glm::vec3 hopper(const Vehicle& v);
    glm::vec3 bucket_at(const Vehicle& v);                       // digger
    inline const glm::vec3 BOOM_PIVOT{0.0f, 1.9f, 1.3f}, CHUTE_PIVOT{0.0f, 1.25f, 2.6f}, ARM_PIVOT{0.0f, 1.1f, -0.55f};
    inline Vehicle& mobile_crane(GameState& s) { return s.vehicles[int(VehicleKind::Crane)]; }
    inline Vehicle& truck(GameState& s) { return s.vehicles[int(VehicleKind::Truck)]; }
    inline Vehicle& digger(GameState& s) { return s.vehicles[int(VehicleKind::Digger)]; }

    // Hooking points in local space. Middle ones carry the thing level; ends let the rest of it hang.
    std::vector<glm::vec3> lift_points(Kind k);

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
        glm::vec3 site;             // middle of the foundation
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
        MoldType, Demold, Steam, UseCrane, Mortar, Drive
    };

    struct Interaction {
        Act act = Act::None;
        int index = 0;              // mold, slot or vehicle; mixers: 0 = station, 1 = truck
    };

    Interaction find_interaction(const GameState& s, int player);
    // The thing under the crosshair (or just beside it) and where on it the paws would close, in its local space.
    uint16_t find_grab_target(const GameState& s, int player, glm::vec3* grip = nullptr);
    // How fast a rat still walks with the load it is dragging.
    float carry_speed(const Player& p);
    std::string interaction_prompt(const GameState& s, const Interaction& i);

    // --- movement (shared with client-side prediction) --------------------------------------------
    struct RatMotion {
        float vel_y = 0.0f;
        float impact = 0.0f;        // speed of the last landing
    };
    // Moves the character one fixed step and returns true when it landed on something this step.
    bool rat_move(physics::World* w, physics::Character* c, RatMotion* m, const PlayerInput& in,
                  bool frozen, float speed_factor, float dt, uint32_t ignore_body, glm::vec3* out_vel);
}
