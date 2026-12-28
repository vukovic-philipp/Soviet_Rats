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
        inline const glm::vec3 MOLD_HOME[2] = {{-1.5f, 0.0f, -4.6f}, {-1.5f, 0.0f, 4.6f}};
        inline const glm::vec3 FOUNDATION{6.5f, 0.0f, 0.0f};
        constexpr float FOUNDATION_TOP = 0.2f;
        inline const glm::vec3 SCRAP{2.0f, 0.0f, 11.0f};
        inline const glm::vec3 HUT{-12.0f, 0.0f, 13.0f};
        inline const glm::vec3 TROWELS{3.5f, 0.0f, 5.0f};
        inline const glm::vec3 SPAWN{-4.0f, 0.5f, 9.5f};
        inline const glm::vec3 DACHA{64.0f, 2.0f, -14.0f};     // building plot across the river
        inline const glm::vec3 PARKING[tune::VEHICLES] = {{8.0f, 0.0f, -9.5f}, {-8.0f, 0.0f, 0.0f}, {-8.0f, 0.0f, -14.0f}, {2.0f, 0.0f, -14.5f}};
        constexpr float PARKING_YAW = 1.5708f;                 // facing east
    }

    constexpr uint32_t STATIC_USER = 1;   // body user value of everything that never moves

    // Piles a digger can fill its bucket from.
    struct Heap { glm::vec3 pos; Kind kind; };
    inline const Heap HEAPS[] = {{yard::SAND, Kind::Sand}, {yard::GRAVEL, Kind::Gravel},
                                 {{78.0f, 0.0f, 6.0f}, Kind::Sand}, {{78.0f, 0.0f, 18.0f}, Kind::Gravel}};

    // Hitboxes of things that do not move by themselves come from their models (PHY-01). Set once before the
    // first world is built; host and clients use the same files.
    void set_assets(const std::string& dir);
    const physics::CollisionMesh* model_mesh(const char* model);   // nullptr (and a log line) if missing

    // Static collision of the yard. The same call builds the host world and a client's prediction world.
    void build_level(physics::World* w);

    // --- things -----------------------------------------------------------------------------------
    std::vector<physics::BoxPart> prop_shape(Kind k);
    float prop_mass(Kind k, Content c);
    const char* prop_model(Kind k);
    // Body of a thing: its mesh while it sits in a slot, boxes while it can move.
    uint32_t make_prop_body(physics::World* w, const Prop& prop, physics::BodyType type);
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
    inline Vehicle& cargo(GameState& s) { return s.vehicles[int(VehicleKind::Cargo)]; }
    inline Vehicle& digger(GameState& s) { return s.vehicles[int(VehicleKind::Digger)]; }

    int mold_of(const GameState& s, uint16_t prop);              // index of the mold, or -1
    inline const glm::vec3 MOLD_LEVER{-1.6f, 0.3f, -0.45f}, MOLD_VALVE{-1.6f, 0.3f, 0.45f};   // local to a mold
    constexpr float MOLD_FLOOR = 0.22f;
    // Whether p is above the tray of a mold (closer than half to its middle, up to 1.8 m over it).
    bool over_mold(const Prop& mold, glm::vec3 p, float half);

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
        None, TakeCement, TakeSand, TakeGravel, TakeRebar, FillWater, StartMixer, FillConcrete,
        MoldType, Demold, Steam, Mortar, Drive
    };

    struct Interaction {
        Act act = Act::None;
        int index = 0;              // mold, slot or vehicle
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
