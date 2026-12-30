#pragma once
// The replicated game state: plain data, filled by the host's simulation and mirrored to clients.
#include <array>
#include <cstdint>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "tuning.hpp"

namespace rats {
    constexpr uint8_t NOBODY = 0xFF;

    enum class Kind : uint8_t {
        Cement, Sand, Gravel, Rebar, Bucket, Trowel,
        PanelWall, PanelWindow, PanelDoor, PanelSlab,
        PanelWall2, PanelWindow2, PanelDoor2, PanelSlab2,     // ASM-10: twice as wide, same order
        PanelStairs, PanelWell,                               // ASM-14: a flight of stairs, and the slab with the hole above it
        Mold, MoldWide,
        Tub,                                                  // ASM-11: mortar
        Lamp, Plug,                                           // ELE: Plug is the loose end of a cable
        Drill,
        Mixer,                                                // PRD-17: the small one on wheels
        Count
    };
    inline bool is_panel(Kind k) { return k >= Kind::PanelWall && k <= Kind::PanelWell; }
    inline bool is_wide(Kind k) { return (k >= Kind::PanelWall2 && k <= Kind::PanelSlab2) || k == Kind::MoldWide; }
    inline bool is_slab(Kind k) { return k == Kind::PanelSlab || k == Kind::PanelSlab2 || k == Kind::PanelWell; }
    inline bool is_mold(Kind k) { return k == Kind::Mold || k == Kind::MoldWide; }
    constexpr int PANEL_KINDS = 4;
    // The panel a slot asks for, and the wide one that fills two such slots.
    inline Kind narrow(Kind k) { return is_panel(k) && is_wide(k) ? Kind(int(k) - PANEL_KINDS) : k; }
    inline Kind widened(Kind k) { return k >= Kind::PanelWall && k <= Kind::PanelSlab ? Kind(int(k) + PANEL_KINDS) : k; }
    // ASM-14: these have a front (+Z), where rats step on and off: they fit their slot in one direction only.
    inline bool has_front(Kind k) { return k == Kind::PanelStairs || k == Kind::PanelWell; }
    // Everything a plan can ask for, for counting: walls, windows, doors, slabs, stairs, stairwells.
    constexpr int PART_KINDS = PANEL_KINDS + 2;
    inline Kind part_kind(int i) { return Kind(i < PANEL_KINDS ? int(Kind::PanelWall) + i : int(Kind::PanelStairs) + i - PANEL_KINDS); }
    inline int part_index(Kind k) { return has_front(k) ? PANEL_KINDS + int(k) - int(Kind::PanelStairs) : int(narrow(k)) - int(Kind::PanelWall); }
    // PRD-06: what the lever of a mold sets next.
    inline Kind next_cast(Kind k) {
        return k == Kind::PanelSlab ? Kind::PanelStairs : k == Kind::PanelWell ? Kind::PanelWall : k == Kind::PanelSlab2 ? Kind::PanelWall2 : Kind(int(k) + 1);
    }
    inline bool rolls(Kind k) { return is_mold(k) || k == Kind::Mixer; }      // pushed around, brakes when let go
    inline bool is_heavy(Kind k) { return is_panel(k) || rolls(k); }
    inline bool is_tool(Kind k) { return k == Kind::Bucket || k == Kind::Trowel || k == Kind::Tub || k == Kind::Drill; }

    enum class Content : uint8_t { Empty, Water, Concrete, Mortar };   // bucket; Mortar: trowel

    enum PropFlags : uint8_t { PropHeld = 1, PropSlotted = 2, PropOnCrane = 4, PropHung = 8 };

    struct Prop {
        uint16_t id = 0;
        Kind kind = Kind::Cement;
        glm::vec3 pos{0.0f};
        glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
        Content content = Content::Empty;
        float quality = 0.0f;      // concrete bucket: mix quality; panel: panel quality; trowel: how full; drill: how deep
        uint8_t flags = 0;
    };

    enum PlayerFlags : uint8_t { PlayerGrounded = 1, PlayerUsing = 4 };

    enum class Death : uint8_t { None, Crushed, RunOver, Fell, Drowned, Mixed, Count };

    enum class Brand : uint8_t { None, RoteFackel, DerStahlmann, Count };      // SIT-02

    struct Player {
        bool active = false;
        char name[16] = {};
        glm::vec3 pos{0.0f};
        glm::vec3 vel{0.0f};
        float yaw = 0.0f, pitch = 0.0f;
        uint16_t held = 0;         // prop id, 0 = empty paws
        float knocked = 0.0f;      // seconds left flat on the back
        float dead = 0.0f;         // seconds until the state sends a replacement
        Death cause = Death::None; // of the current or last death
        float drag = 0.0f;         // 0..1: how much the held thing slows this rat down
        float breath = 1.0f;       // 1 = full, 0 = drowned
        uint8_t vehicle = NOBODY;  // the one this rat drives
        uint8_t flags = 0;
        Brand smokes = Brand::None;
        float burns = 0.0f;        // seconds until that cigarette is finished
        float sick = 0.0f;         // seconds left of having smoked too much
        float muddy = 0.0f;        // ASM-13: seconds until the mortar is out of the eyes
    };

    // What is in a mold. The mold itself is a thing on casters: the prop it points to.
    struct Mold {
        uint16_t prop = 0;
        Kind type = Kind::PanelWall;
        bool rebar = false;
        uint8_t buckets = 0;
        float mix = 0.0f;          // average quality of the poured buckets
        float tamp = 0.0f;
        float cure = 0.0f;         // 0..1
    };

    enum class MixerState : uint8_t { Loading, Mixing, Ready };
    enum Ingredient { IngCement, IngSand, IngGravel, IngWater, IngCount };

    struct Mixer {
        MixerState state = MixerState::Loading;
        uint8_t count[IngCount] = {};
        float progress = 0.0f;
        float quality = 0.0f;
        uint8_t buckets_left = 0;
    };

    // PRD-17: the small mixer every site has. Like a mold it is a thing on wheels: the prop it points to.
    struct HandMixer {
        uint16_t prop = 0;
        Mixer drum;
    };
    constexpr int HAND_MIXER = -1;     // where a mixer is meant: this one instead of a vehicle

    // A cable with a hook. The load hangs freely from the point it was hooked at.
    struct Hoist {
        glm::vec3 tip{4.0f, 7.0f, 0.0f};   // where the cable leaves the crane
        float rope = 3.0f;
        glm::vec3 hook{4.0f, 4.0f, 0.0f};
        uint16_t attached = 0;
        uint8_t turn = 0;          // quarter turn the tag line steers the load to
    };

    enum class VehicleKind : uint8_t { Crane, Truck, Digger, Cargo, Titan };   // Truck mixes cement, Cargo hauls, Titan is the ultra heavy crane
    inline bool is_crane(VehicleKind k) { return k == VehicleKind::Crane || k == VehicleKind::Titan; }

    // One struct for all of them; each kind uses its part. The index in GameState::vehicles is the parking place.
    struct Vehicle {
        uint8_t model = 0;         // SHOP-01: 0 = nothing stands here, 1 = standard, 2 = heavy
        VehicleKind kind = VehicleKind::Crane;
        glm::vec3 pos{0.0f};
        glm::quat rot{1.0f, 0.0f, 0.0f, 0.0f};
        glm::vec3 vel{0.0f};
        uint8_t driver = NOBODY;
        bool working = false;      // false: driving, true: boom / chute / arm
        bool beacon = false;       // VEH-09: warning lights on the roof
        float steer = 0.0f;        // -1..1
        float wheel_drop = 0.0f;   // mean suspension length (m)
        float swing = 0.0f;        // radians: boom, chute or digger house
        float lift = 0.2f;         // boom elevation (rad) / bucket height (m)
        float reach = 5.0f;        // boom length / bucket distance (m)
        Hoist hoist;               // cranes
        Mixer mixer;               // cement truck
        Kind load = Kind::Sand;    // digger bucket
        uint8_t loads = 0;
    };

    struct SlotState {
        uint16_t prop = 0;         // 0 = empty; two slots name the same wide panel
        bool mortared = false;
        uint8_t joints = 0;        // ASM-12: a bit per entry of joint_points() that has mortar already
    };

    // ASM-11: what is in the mortar tub. The tub itself is a thing: the prop it points to.
    struct Tub {
        uint16_t prop = 0;
        uint8_t cement = 0, sand = 0, water = 0;
        float stirred = 0.0f;      // 0..1
        uint8_t dollops = 0;       // ready to use
    };
    // ASM-12: mortar in the air, and the marks it leaves.
    struct Blob { glm::vec3 pos{0.0f}, vel{0.0f}; uint8_t by = NOBODY; };
    struct Splat { glm::vec3 pos{0.0f}, normal{0.0f, 1.0f, 0.0f}; };

    // ELE: the ends of a cable are the mains, a lamp (its number) or, for `to`, a plug lying or carried around.
    constexpr int8_t MAINS = -1, LOOSE = -2;
    // Auto: laid by itself round a corner. Pinned: by a rat. Canal: one end of a drilled canal, they come in pairs.
    enum class BendKind : uint8_t { Auto, Pinned, Canal, Count };
    struct Bend {
        glm::vec3 pos{0.0f};
        BendKind kind = BendKind::Auto;
        uint16_t on = 0;           // the panel it is fixed to, 0 = something that never falls
        glm::vec3 normal{0.0f, 1.0f, 0.0f};      // of the wall under a pin
    };
    struct Canal { uint16_t panel = 0; glm::vec3 at{0.0f}; };      // ELE-10: in the middle of the panel, in its local space
    struct Cable {
        int8_t from = MAINS, to = LOOSE;
        uint16_t plug = 0;         // the thing at the loose end
        std::vector<Bend> bends;
        glm::vec3 seen{0.0f};      // host only: where the loose end last was in sight of the last bend
    };
    struct Power {
        bool on = false;           // the main switch
        uint16_t hung = 0;         // a bit per lamp of the contract that is under its ceiling
        std::vector<Cable> cables;
        std::vector<Canal> canals;
    };

    struct ContractState {
        int32_t id = 0;            // see contract_at()
        float time = 0.0f;
        bool done = false;
        uint8_t stars = 0;
        int32_t pay = 0;
        float quality = 0.0f;      // average over the placed panels
        uint8_t deaths = 0;
        float home = 0.0f;         // seconds until everybody returns to the bureau, once done
    };

    // LOAD: what comes along to the site.
    struct Loadout {
        uint8_t machine[tune::MACHINES] = {1, 1, 1, 1, 0, 0, 0, 0, 1};    // how many of each entry of machines(), together at most tune::VEHICLES
        uint8_t molds = tune::MOLDS;                       // the contract says how many fit
        uint8_t wide = 0;                                  // wide molds, they take up a place each
        uint8_t buckets = tune::BUCKETS, trowels = tune::TROWELS;
    };
    enum LoadRow { LoadMachines, LoadMolds, LoadWide, LoadBuckets, LoadTrowels, LoadSign, LoadRows };

    enum class DeskPage : uint8_t { Home, Contracts, Paper, Packing, Pool, Shop, Machines, Count };   // Machines: LOAD-05
    enum HomeRow { HomeContracts, HomePool, HomeShop, HomeRows };

    // The computer in the bureau (BUR-02). One rat works it, everybody sees what it does.
    struct Desk {
        uint8_t user = NOBODY;
        DeskPage page = DeskPage::Home;
        uint8_t row = 0;           // chosen line of the page
        int32_t contract = 0;      // the one under the cursor
        float signing = 0.0f;      // seconds until the site is loaded, once signed
    };

    // CON-05: what this bureau has achieved so far. The host's client keeps it in a file.
    struct Ledger {
        uint8_t stars[tune::MAX_CONTRACTS] = {};   // best so far + 1, 0 = never finished
        int32_t bulbles = 0;
        std::array<uint16_t, tune::MACHINES> owned{1};     // how many of each entry of machines(); a new bureau has one crane
        uint32_t board = 0;                        // CON-09: decides which generated contracts are on offer
        int32_t orders = 0;                        // generated contracts finished
    };

    enum class Sound : uint8_t { Grab, Throw, Thud, Splash, Pour, Ding, Clunk, Squeak, Click, Jump, Tamp, Buzzer, Fanfare, Splat, Dig, Engine, Horn, Cough, Slap, Zap, Count };

    struct Event {
        uint32_t seq = 0;
        Sound sound = Sound::Click;
        glm::vec3 pos{0.0f};
    };
    constexpr int EVENT_HISTORY = 16;

    struct GameState {
        Player players[tune::MAX_PLAYERS];
        std::vector<Prop> props;
        Mold molds[tune::MOLDS];
        bool steam[tune::MOLDS] = {};
        Vehicle vehicles[tune::VEHICLES];
        HandMixer mixer;
        std::vector<SlotState> slots;
        Tub tub;
        std::vector<Blob> blobs;
        std::vector<Splat> splats; // the newest last, at most tune::SPLATS
        Power power;
        ContractState contract;
        bool bureau = false;       // in the container, not on a site
        Desk desk;
        Ledger ledger;
        Loadout loadout;           // on the packing list, then on the site
        Event events[EVENT_HISTORY];
        uint32_t event_seq = 0;
    };

    // What one player is pressing. "presses" count up so that a lost packet cannot lose a press.
    enum Buttons : uint8_t { BtnJump = 1, BtnSprint = 2, BtnUse = 4, BtnDown = 8 };
    enum Press { PressGrab, PressThrow, PressUse, PressRotate, PressRespawn, PressBeacon, PressHorn, PressCount };

    struct PlayerInput {
        float move_x = 0.0f, move_y = 0.0f;   // right, forward
        float yaw = 0.0f, pitch = 0.0f;
        uint8_t buttons = 0;
        uint8_t presses[PressCount] = {};
    };

    inline const Prop* find_prop(const GameState& s, uint16_t id) {
        if (id) for (const Prop& p : s.props) if (p.id == id) return &p;
        return nullptr;
    }
    inline Prop* find_prop(GameState& s, uint16_t id) {
        if (id) for (Prop& p : s.props) if (p.id == id) return &p;
        return nullptr;
    }
}
