#pragma once
// Pure functions over the game state plus the static data of the yard. Used by the host's simulation
// and by clients (prompts, ghosts, prediction), so both always agree.
#include <array>
#include <string>
#include <vector>

#include <spaghetti/physics.hpp>

#include "lands.hpp"
#include "state.hpp"
#include "terrain.hpp"

namespace rats {
    namespace physics = spaghetti::physics;

    // --- the yard ---------------------------------------------------------------------------------
    // Coordinates of the meadow. Rules ask base_of(state) instead, which knows the other lands as well.
    namespace yard {
        inline const glm::vec3 CEMENT{-13.0f, 0.0f, -5.0f};
        inline const glm::vec3 SAND{-14.0f, 0.0f, 0.0f};
        inline const glm::vec3 GRAVEL{-13.0f, 0.0f, 5.0f};
        inline const glm::vec3 REBAR{-7.0f, 0.0f, -7.0f};
        inline const glm::vec3 TAP{-9.0f, 0.0f, 7.0f};
        inline const glm::vec3 MOLD_HOME[tune::MOLDS] = {{-1.5f, 0.0f, -4.6f}, {-1.5f, 0.0f, 4.6f}, {-1.5f, 0.0f, -9.0f}, {7.0f, 0.0f, 8.0f}};
        inline const glm::vec3 FOUNDATION{6.5f, 0.0f, 0.0f};
        constexpr float FOUNDATION_TOP = 0.2f;
        inline const glm::vec3 SCRAP{2.0f, 0.0f, 11.0f};
        inline const glm::vec3 SPAWN{-4.0f, 0.5f, 9.5f};
        inline const glm::vec3 DACHA{64.0f, 2.0f, -14.0f};     // building plot across the river
        inline const glm::vec3 PARKING[tune::VEHICLES] = {{-13.9f, 0.0f, 14.6f}, {-10.5f, 0.0f, 14.0f}, {-1.4f, 0.0f, 15.6f}, {5.8f, 0.0f, 14.4f},
                                                              {-17.6f, 0.0f, 14.6f}, {10.2f, 0.0f, 14.4f}};
        constexpr float PARKING_YAW = 0.0f;                    // beside the office container, facing the yard (WLD-07)
    }

    constexpr uint32_t STATIC_USER = 1;   // body user value of everything that never moves

    // --- levels -----------------------------------------------------------------------------------
    // A level is the number of a contract, or the bureau where contracts are signed (BUR-01).
    constexpr int BUREAU = -1;
    struct Contract;
    int level_of(const GameState& s);
    Land land_of(const GameState& s);
    const World& world_at(int level);                 // WLD-08
    const World& world_of(const GameState& s);
    const Contract& contract_of(const GameState& s);
    const Base& base_of(const GameState& s);
    glm::vec3 spawn_point(const GameState& s, int player);

    // The inside of the container, floor at y = 0, the desk at its west end. Matches bureau() in make_assets.py.
    inline const glm::vec3 BUREAU_HALF{3.0f, 1.15f, 1.3f};
    inline const glm::vec3 BUREAU_SCREEN{-2.27f, 0.84f, 0.0f}, BUREAU_DOOR{2.9f, 0.7f, 0.0f};   // the screen faces +X
    inline const glm::vec3 BUREAU_STOOL{-1.6f, 0.0f, 0.0f};         // its seat is 0.33 high
    constexpr float SCREEN_W = 0.44f, SCREEN_H = 0.33f;

    // Everything that stands on a level and is not scenery: collision and drawing use the same list.
    struct StaticThing { const char* model; glm::vec3 pos; float scale = 1.0f; float yaw = 0.0f; };
    std::vector<StaticThing> level_things(int level);

    // Hitboxes of things that do not move by themselves come from their models (PHY-01). Set once before the
    // first world is built; host and clients use the same files.
    void set_assets(const std::string& dir);
    const physics::CollisionMesh* model_mesh(const char* model);   // nullptr (and a log line) if missing

    // Static collision of a level. The same call builds the host world and a client's prediction world.
    void build_level(physics::World* w, int level);

    // --- things -----------------------------------------------------------------------------------
    std::vector<physics::BoxPart> prop_shape(Kind k);
    float prop_mass(Kind k, Content c);
    const char* prop_model(Kind k);
    // Body of a thing: its mesh while it sits in a slot, boxes while it can move.
    uint32_t make_prop_body(physics::World* w, const Prop& prop, physics::BodyType type);
    glm::vec3 prop_half_extents(Kind k);
    const char* kind_name(Kind k);
    float ray_boxes(const std::vector<physics::BoxPart>& parts, glm::vec3 o, glm::vec3 d, float limit);   // distance, or -1
    // Point of the thing closest to p (world space). Openings in panels are open.
    glm::vec3 closest_point(const Prop& prop, glm::vec3 p);

    glm::vec3 forward_of(float yaw);
    glm::quat yaw_quat(float yaw);      // turns local -Z to forward_of(yaw)
    glm::vec3 look_dir(float yaw, float pitch);
    glm::vec3 eye_of(const Player& p);

    // --- tool rack --------------------------------------------------------------------------------
    // SIT-01: hangs on the yard side of the office container; trowels on hooks, buckets on the shelf below.
    constexpr int HOOKS = tune::TROWELS;
    glm::vec3 rack_at(const Base& b);
    glm::vec3 hook_at(const Base& b, int i);          // where a hanging trowel is
    glm::quat hook_pose();                            // handle up, mortar side to the front
    glm::vec3 bucket_spot(const Base& b, int i);
    // SIT-02: the cigarette machine under the window of the office container, one drawer for each brand.
    glm::vec3 machine_at(const Base& b);
    glm::vec3 drawer_at(const Base& b, Brand brand);
    const char* brand_name(Brand brand);              // a name: the same in every language

    // PRD-17: the small mixer. Its mouth takes ingredients and gives concrete.
    inline const glm::vec3 MIXER_MOUTH{0.0f, 1.08f, -0.34f};
    glm::vec3 mixer_mouth(const Prop& mixer);
    inline Mixer& drum_of(GameState& s, int which) { return which == HAND_MIXER ? s.mixer.drum : s.vehicles[which].mixer; }

    glm::vec3 tub_spot(const Base& b);                // ASM-11: beside the tool rack

    // --- mortar -----------------------------------------------------------------------------------
    // ASM-12: where a seated panel needs mortar: walls at both ends and the foot, slabs on every wall below them.
    std::vector<glm::vec3> joint_points(const GameState& s, int slot);
    int trowel_load(const Prop& trowel);              // dollops on it
    bool over_tub(const Prop& tub, glm::vec3 p);

    // --- electricity (ELE) ------------------------------------------------------------------------
    struct PowerPlace { glm::vec3 post, drum, crate; float yaw; };      // main switch, cable drum, box of lamps
    PowerPlace power_place(const Contract& c);        // only there if the contract wants lamps
    inline const glm::vec3 PLUG_TAIL{0.0f, 0.0f, 0.1f};                 // where the cable goes into the plug
    glm::vec3 lamp_spot(const Contract& c, int lamp);
    inline bool lamp_hung(const GameState& s, int lamp) { return s.power.hung >> lamp & 1; }
    bool lamp_open(const GameState& s, int lamp);     // its ceiling is there, the lamp is not
    bool lamp_lit(const GameState& s, int lamp);
    int lamps_lit(const GameState& s);
    glm::vec3 socket_at(const GameState& s, int end); // of a lamp or MAINS
    bool joined(const GameState& s, int a, int b);    // by cables, over any number of lamps
    const Cable* cable_of(const GameState& s, uint16_t plug);
    bool live(const GameState& s, const Cable& c);    // power on its loose end
    bool can_plug(const GameState& s, const Cable& c, int end);
    std::vector<glm::vec3> cable_path(const GameState& s, const Cable& c);
    float cable_left(const GameState& s, const Cable& c);
    glm::vec3 drill_spot(const Contract& c);
    // Where a rat's look meets something that never moves, and which way that faces. Things, rats and vehicles are looked past.
    bool aimed_surface(physics::World* w, const Player& p, float reach, glm::vec3* pos, glm::vec3* normal);
    // ELE-10: the canal the drill in a rat's paws would make; false if there is no panel, no room, or already one.
    bool aimed_canal(const GameState& s, int player, Canal* out);
    glm::vec3 canal_axis(const Prop& panel);                                 // world space, from side 0 to side 1
    glm::vec3 canal_end(const Prop& panel, const Canal& canal, int side);
    int canal_side(const Prop& panel, glm::vec3 eye);
    int cable_at(const GameState& s, int lamp);       // the one that can be pulled out there, or -1

    // --- vehicles ---------------------------------------------------------------------------------
    // Body origin: on the ground between the wheels. Forward is local -Z.
    const char* vehicle_name(VehicleKind kind);
    std::vector<physics::BoxPart> vehicle_shape(VehicleKind kind);
    std::vector<physics::WheelDesc> vehicle_wheels(VehicleKind kind);
    glm::vec3 vehicle_eye(const GameState& s, int vehicle);      // the driver's eyes
    glm::quat vehicle_seat(const GameState& s, int vehicle);     // where the seat faces; the digger's turns with its house
    glm::vec3 vehicle_closest(const Vehicle& v, glm::vec3 p);
    void rest_arm(Vehicle& v);                      // boom, chute or arm as they are when it is parked
    glm::vec3 boom_pivot(const Vehicle& v);                      // cranes, local
    glm::vec3 boom_tip(const Vehicle& v);
    glm::vec3 chute_tip(const Vehicle& v);                       // cement truck
    glm::vec3 hopper(const Vehicle& v);
    glm::vec3 bucket_at(const Vehicle& v);                       // digger
    // Its outer section ends TITAN_MOUTH from the pivot; the ones inside it are TITAN_SECTION long (titan_crane.blend).
    inline const glm::vec3 TITAN_PIVOT{0.0f, 3.1f, 1.9f};
    constexpr float TITAN_MOUTH = 5.6f, TITAN_SECTION = 6.05f;
    inline const glm::vec3 BOOM_PIVOT{0.0f, 2.55f, 1.3f}, CHUTE_PIVOT{0.0f, 1.25f, 2.6f}, ARM_PIVOT{0.0f, 1.1f, -0.55f};
    // The first vehicle of a kind has a place of its own. Something else may stand there if none of the kind came along.
    inline Vehicle& mobile_crane(GameState& s) { return s.vehicles[int(VehicleKind::Crane)]; }
    inline Vehicle& truck(GameState& s) { return s.vehicles[int(VehicleKind::Truck)]; }
    inline Vehicle& cargo(GameState& s) { return s.vehicles[int(VehicleKind::Cargo)]; }
    inline Vehicle& digger(GameState& s) { return s.vehicles[int(VehicleKind::Digger)]; }

    // --- machines ---------------------------------------------------------------------------------
    // SHOP: everything the motor shop sells. The index is the one in Ledger::owned and Loadout::machine: only ever add at the end.
    struct Machine {
        const char* name;
        VehicleKind kind;
        uint8_t model;              // as Vehicle::model
        int price;                  // bulbles
        const char* text;           // what is good about it
    };
    const std::vector<Machine>& machines();
    int machine_of(VehicleKind kind, uint8_t model);             // index in machines(), or -1
    std::vector<int> pool_of(const Ledger& l);                   // what the bureau owns
    std::vector<int> shop_list();                                // everything there is, the kinds together: nothing ever sells out
    constexpr int SHELVES = 4;                                   // SHOP-04: cranes of all kinds, cement trucks, excavators, cargo trucks
    int shelf_of(int machine);
    inline int owned_of(const Ledger& l, int machine) { return machine >= 0 && machine < tune::MACHINES ? l.owned[size_t(machine)] : 0; }
    inline bool owns(const Ledger& l, int machine) { return owned_of(l, machine) > 0; }
    float boom_min(const Vehicle& v);
    float boom_max(const Vehicle& v);
    float telescope_speed(const Vehicle& v);
    float rope_max(const Vehicle& v);
    float cable_force(const Vehicle& v);                         // N
    float lift_speed(const Vehicle& v);
    int   drum_capacity(const Vehicle& v);                       // ingredients
    float mix_speed(const Vehicle& v);
    int   scoops_of(const Vehicle& v);
    float top_speed(const Vehicle& v);

    // LOAD-02: the best machine of every kind, as many molds as fit, all tools.
    Loadout usual_loadout(const Ledger& l, const Contract& c);
    // LOAD-05: one more or one fewer of a machine; false if there is none left at home, no place on the site or nothing to leave.
    bool change_machine(Loadout* l, const Ledger& book, int machine, int step);
    // One more, or none at all once there cannot be more: with a single one this is a tick.
    bool toggle_machine(Loadout* l, const Ledger& book, int machine);
    int machines_in(const Loadout& l);
    // WLD-07: which machine stands on which place, -1 = none. The best of each kind has the place of its kind.
    std::array<int, tune::VEHICLES> line_up(const Loadout& l);
    glm::vec3 parking_spot(const Base& b, int place, VehicleKind kind);      // wide ones stand clear of the container
    // LOAD-03: one step more or fewer of what a row of the packing list counts; false if there is nothing to change.
    bool change_loadout(Loadout* l, const Contract& c, int row, int step);
    // Never more than fits, never less than it takes to finish: one ordinary mold, a bucket, a trowel.
    void clamp_loadout(Loadout* l, const Contract& c);

    int mold_of(const GameState& s, uint16_t prop);              // index of the mold, or -1
    inline int buckets_for(const Mold& m) { return tune::BUCKETS_PER_PANEL * (is_wide(m.type) ? 2 : 1); }
    glm::quat cast_pose(Kind panel);                             // how a panel lies in its mold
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
        float yaw;                  // radians: 0 or half pi; parts with a front any quarter turn
        int storey;
        std::vector<int> supports;  // slots that must be filled first
    };

    constexpr float STOREY = tune::PANEL_H + tune::SLAB_T;
    // ASM-14: the stairs of a storey, in the space of their slot (its origin is STAIRS_MIDDLE above the floor, the front is +Z).
    // They match art/site/stairs.blend.
    constexpr float STAIRS_MIDDLE = 1.0f, STAIR_RISE = 0.22f, STAIR_RUN = 0.275f, LANDING = 1.1f;
    constexpr float SCAFFOLD_GAP = 0.2f;        // between the wall and the scaffold

    enum class Category : uint8_t { Small, Medium, Large, Gigantic, Holiday, Count };   // CON-07

    struct Contract {
        const char* name = "";
        const char* order = "";     // the Ministry's telegram
        Category category = Category::Small;
        Land land = Land::Meadow;
        float deadline = 0.0f;      // seconds, 0 = none
        float min_quality = 0.0f;
        int base_pay = 0;
        glm::vec3 site{0.0f};       // middle of the foundation
        int molds = 2;
        int rooms = 1;              // in a row, west to east: decides foundation and scaffold
        float stairs = 0.0f;        // z of the scaffold, from the middle of the building
        std::vector<glm::vec3> pads;   // a piece of foundation under each room, or none: foundation_model
        int number = 0;             // CON-09: printed behind the name of a generated one, 0 = written by hand
        const char* closing = "";   // and the last words of its telegram
        int storeys = 1;
        std::vector<Slot> slots;
        std::vector<int> lamps;     // ELE-01: the slabs that get a lamp, at most tune::MAX_LAMPS
        std::shared_ptr<const World> world;   // WLD-08; none: the map of the land drawn by hand
    };

    // The ones written by hand. Everything that has the number of a contract asks contract_at, which knows the rest too.
    const std::vector<Contract>& contracts();
    std::vector<int> contracts_in(Category category);
    int molds_for(Category category);
    void add_lamp(Contract& c, int slab);
    int add_slot(Contract& c, Kind kind, float x, float z, float yaw, int storey, std::vector<int> supports = {});   // its index

    // --- generated contracts (CON-09, orders.cpp) -------------------------------------------------
    // Numbers (all of them fit into 32 bits, on the wire and in saves):
    //   0 .. 31        written by hand, on the map drawn by hand
    //   bit 29         written by hand, in a world of its own: place in contracts(), seed of the world
    //   bit 30         generated; the bits below tell whether in a world of its own (or on a map drawn by hand: only in old
    //                  saves) and whether with lamps, see orders.cpp
    bool is_generated(int id);
    int by_hand(int id);                              // the place in contracts() and in the ledger, -1 if generated
    int in_a_world(int by_hand, uint32_t seed);       // the same contract somewhere else
    bool contract_exists(int id);                     // numbers from saves and from the wire
    const Contract& contract_at(int id);
    int old_offer(uint32_t board, Category category, int place, bool own = false);     // CON-09 before 0.16, or (own) before 0.19; for the tests
    int offer(uint32_t board, Category category, int place);         // number of the contract at this place of a board
    uint32_t next_board(uint32_t board);
    std::vector<int> offers_in(const Ledger& book, Category category);   // what the computer lists: new ones first
    std::vector<const char*> order_texts();           // all names and telegrams, for the translations
    const char* category_name(Category c);
    const char* foundation_model(const Contract& c);
    // ASM-09: one module per storey rats have to climb, at the east end of the building. None if it has stairs of its own.
    std::vector<glm::vec3> scaffold_modules(const Contract& c);
    bool has_stairs(const Contract& c);         // ASM-14
    float arm_needed(const Contract& c);        // how long a boom sets every part from above, 3 m from the north or south front
    bool slot_open(const Contract& c, const std::vector<SlotState>& slots, int index);
    int next_slot(const Contract& c, int index, glm::vec3 along);   // the same kind of slot one step further, or -1
    std::vector<int> carriers(const Contract& c, int index);   // the slots this one physically rests on
    bool slot_stands(const Contract& c, const std::vector<SlotState>& slots, int index);   // enough of them left?
    // Where a panel is that fills this slot, or this one and a second (wide parts).
    struct Seat { glm::vec3 pos; glm::quat rot; };
    Seat seat_of(const Contract& c, int slot, int second = -1);
    // Index of the open, empty slot this panel is close enough to snap into, or -1.
    int snap_slot(const GameState& s, const Prop& panel);
    // ASM-10: both slots of a wide panel; the second is -1 for an ordinary one. {-1, -1}: nothing in reach.
    std::array<int, 2> snap_slots(const GameState& s, const Prop& panel);
    void score(const Contract& c, ContractState* state);

    // --- interaction ------------------------------------------------------------------------------
    enum class Act : uint8_t {
        None, TakeCement, TakeSand, TakeGravel, TakeRebar, FillWater, StartMixer, FillConcrete,
        MoldType, Demold, Steam, Scoop, Drive, Computer, LockedDoor, Cigarette,
        TakeLamp, TakeCable, PlugIn, WindUp, MainSwitch, Drill, Feed
    };

    struct Interaction {
        Act act = Act::None;
        int index = 0;              // mold, slot, vehicle or brand; mixers: HAND_MIXER or the vehicle; cables: MAINS or the lamp; Feed: canal
    };

    Interaction find_interaction(const GameState& s, int player);
    // The thing under the crosshair (or just beside it) and where on it the paws would close, in its local space.
    uint16_t find_grab_target(const GameState& s, int player, glm::vec3* grip = nullptr);
    // How fast a rat still walks with the load it is dragging.
    float carry_speed(const Player& p);

    // --- movement (shared with client-side prediction) --------------------------------------------
    struct RatMotion {
        float vel_y = 0.0f;
        float impact = 0.0f;        // speed of the last landing
    };
    // Moves the character one fixed step and returns true when it landed on something this step.
    bool rat_move(physics::World* w, physics::Character* c, RatMotion* m, const World& world, const PlayerInput& in,
                  bool frozen, float speed_factor, float dt, uint32_t ignore_body, glm::vec3* out_vel);
}
