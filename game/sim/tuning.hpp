#pragma once
// Every tunable number of the game. Mirrors docs/GDD.md section 13: change both together.
namespace rats::tune {
    constexpr float PANEL_W = 2.4f, PANEL_H = 2.0f, PANEL_T = 0.24f;
    constexpr float SLAB_T = 0.2f;
    constexpr float SLAB_W = PANEL_W + PANEL_T;       // reaches the middle of the walls below
    constexpr float PANEL_PITCH = PANEL_W + PANEL_T;  // from one slot to the next in a row
    constexpr float WIDE_W = PANEL_PITCH + PANEL_W;   // a wall over two slots, the corner between them included
    constexpr float PANEL_MASS = 120.0f;
    constexpr float MOLD_MASS = 160.0f;               // wide ones weigh twice as much
    constexpr float MOLD_ROLLING = 0.05f, MOLD_BRAKED = 1.0f;      // friction of its casters
    constexpr float MOLD_SPILL = 0.7f;                // wet concrete runs out when its up axis tips below this

    constexpr float RAT_CARRY_FORCE = 700.0f;         // N per holder, applied at the point it grabbed
    constexpr float RAT_WRIST = 30.0f, RAT_WRIST_PANEL = 150.0f;   // Nm per holder against tipping
    constexpr float RAT_WALK = 3.8f, RAT_SPRINT = 6.0f, RAT_JUMP = 5.0f;
    constexpr float RAT_RADIUS = 0.28f, RAT_HEIGHT = 1.0f;
    constexpr float RAT_FEET = 0.45f;                 // feet are this far below the character position
    constexpr float RAT_EYE = 0.35f;                  // eyes are this far above the character position
    constexpr float REACH = 2.2f;                     // stations
    constexpr float GRAB_REACH = 1.9f;                // from the eyes to the grabbed point
    constexpr float HOLD_NEAR = 0.7f, HOLD_FAR = 1.4f, HOLD_LIGHT = 1.15f;   // light things are always carried this far out
    constexpr float GRIP_BREAK = 1.8f;                // a grip this far behind the paws slips
    constexpr float HOOK_REACH = 0.6f;                // a trowel let go this close to a free hook hangs on it
    constexpr float THROW_SPEED = 8.0f;
    constexpr float KNOCK_SPEED = 5.5f;
    constexpr float KNOCK_TIME = 1.5f;

    constexpr float RESPAWN_SECONDS = 6.0f;
    constexpr float KILL_MASS = 40.0f, KILL_SPEED = 2.2f;          // heavy things
    constexpr float KILL_LIGHT_MASS = 8.0f, KILL_LIGHT_SPEED = 10.5f;
    constexpr float FALL_KILL = 10.5f;                             // landing speed: 5.6 m
    constexpr float DROWN_SECONDS = 4.0f;
    constexpr float FUNERAL_COST = 0.05f, FUNERAL_MAX = 0.5f;      // of the pay, per dead rat

    constexpr float MIX_SECONDS = 8.0f;
    constexpr float MIX_MIN_QUALITY = 0.5f;
    constexpr int   BUCKETS_PER_BATCH = 4;
    constexpr int   RECIPE_ITEMS = 6;                 // 1 cement + 2 sand + 2 gravel + 1 water
    constexpr int   BUCKETS_PER_PANEL = 2;
    constexpr float REBAR_PENALTY = 0.25f;
    constexpr float TAMP_PER_JUMP = 0.05f, TAMP_MAX = 0.2f;
    constexpr float CIGARETTE_SECONDS = 60.0f;
    constexpr float SMOKE_LIMIT = 2.5f;               // cigarettes a rat can take ...
    constexpr float SMOKE_FADE = 240.0f;              // ... and the seconds it needs to get over one
    constexpr float SICK_SECONDS = 8.0f, COUGH_EVERY = 1.9f;
    constexpr float CURE_SECONDS = 25.0f, STEAM_MULTIPLIER = 2.5f;

    // ASM-11 to ASM-13: mortar
    constexpr int   TUB_CEMENT = 1, TUB_SAND = 2, TUB_WATER = 1;   // for one tub ...
    constexpr int   TUB_DOLLOPS = 32;                 // ... which gives this many dollops
    constexpr int   TUB_LOW = 8;                      // from here on a new batch may go in
    constexpr float STIR_METRES = 7.0f;               // way of the trowel through the tub until it is mixed
    constexpr int   TROWEL_DOLLOPS = 4;               // on a full trowel
    constexpr float FLING_SPEED = 10.0f, FLING_LIFT = 1.0f, FLING_SECONDS = 0.2f;
    constexpr float MORTAR_SPLASH = 0.6f;             // joints this close to a splat are filled
    constexpr float MUD_SECONDS = 5.0f;
    constexpr int   SPLATS = 24, BLOBS = 16;

    // ELE: electricity
    constexpr int   MAX_LAMPS = 10;                   // of a contract
    constexpr float LAMP_DROP = 0.2f;                 // its middle below the ceiling
    constexpr float LAMP_SNAP = 0.6f, PLUG_SNAP = 0.5f;
    constexpr float CABLE_LENGTH = 40.0f;             // m, along all its bends
    constexpr float CABLE_PULL = 1200.0f;             // N: more than a rat
    constexpr int   CABLE_BENDS = 32, LOOSE_CABLES = 4, MAX_CABLES = 16;

    constexpr float PIN_LIFT = 0.04f;                 // the cable runs this far off the wall
    constexpr float PIN_REACH = 2.6f;                 // from the eyes to the wall
    constexpr float DRILL_REACH = 2.2f, DRILL_SECONDS = 1.5f;
    constexpr int   MAX_CANALS = 32;

    constexpr float SNAP_DIST = 0.6f, SNAP_ANGLE_DEG = 20.0f;
    constexpr float STAIRS_DROP = 2.1f;               // ASM-14: stairs find their slot from this much higher up as well: the top of the walls around it
    constexpr float LATE_PENALTY_PER_MIN = 0.1f, LATE_SHARE = 0.01f;     // or per this share of the deadline, if that is longer

    // ASM-07: energy (J) of a blow that shakes a standing part out of its slot. A panel at 1.35 / 2.4 / 3.2 m/s.
    constexpr float BREAK_LOOSE = 110.0f, BREAK_LOADED = 350.0f, BREAK_MORTARED = 600.0f;
    constexpr float BREAK_FROM_ABOVE = 0.35f;         // of the speed counts when something comes down on a part
    constexpr float BREAK_MIN_SPEED = 0.8f;           // slower touches are never looked at

    constexpr float SIGN_SECONDS = 2.0f;              // from the signature to the site
    constexpr float RETURN_SECONDS = 25.0f;           // from the inspection back to the bureau

    constexpr float CRANE_LIFT_SPEED = 1.8f;
    constexpr float ROPE_MIN = 0.6f, ROPE_MAX = 18.0f;
    constexpr float CABLE_FORCE = 6000.0f;
    constexpr float CRANE_GRAB_RADIUS = 1.4f;

    constexpr float DRIVE_SPEED = 9.0f, DIGGER_SPEED = 3.5f;
    constexpr float BOOM_MIN = 4.5f, BOOM_MAX = 16.0f, BOOM_LOW = 0.12f, BOOM_HIGH = 1.25f;
    constexpr float BOOM_SLEW = 0.55f, BOOM_LUFF = 0.35f, BOOM_TELESCOPE = 1.2f, BOOM_SLEW_ACCEL = 0.6f;
    constexpr float BOOM_TIP_SPEED = 5.0f;            // m/s: a long boom swings slower
    constexpr float DIG_REACH_MIN = 2.1f, DIG_REACH_MAX = 4.0f, DIG_LOW = -0.3f, DIG_HIGH = 3.2f;
    constexpr float DIG_SPEED = 1.6f, DIG_SWING = 0.9f;
    constexpr int   DIG_SCOOPS = 4;
    constexpr int   TRUCK_CAPACITY = 24;
    constexpr int   MIXER_CAPACITY = 12;              // PRD-17: the small mixer on wheels
    constexpr float MIXER_SPEED = 0.7f, MIXER_MASS = 90.0f;
    constexpr float MIXER_RADIUS = 0.6f;              // around its mouth, things fall in
    constexpr float HOPPER_RADIUS = 1.1f;             // around the hopper, things fall in
    constexpr float POUR_SECONDS = 1.2f;
    // SHOP-02: what the heavy models do better
    constexpr float HEAVY_BOOM_MAX = 21.0f, HEAVY_LIFT_SPEED = 2.8f;
    constexpr int   HEAVY_CAPACITY = 36, HEAVY_SCOOPS = 8;
    constexpr float HEAVY_MIX = 1.6f, HEAVY_DRIVE = 1.35f;

    // VEH-13: the ultra heavy crane. Its arm has five sections that slide out of the outer one.
    constexpr int   TITAN_SECTIONS = 5;
    constexpr float TITAN_BOOM_MIN = 6.8f, TITAN_BOOM_MAX = 34.0f, TITAN_TELESCOPE = 2.4f;
    constexpr float TITAN_LIFT_SPEED = 3.6f, TITAN_ROPE_MAX = 38.0f, TITAN_CABLE_FORCE = 15000.0f;
    constexpr float TITAN_SPEED = 7.0f, TITAN_MASS = 14000.0f;

    constexpr float VEHICLE_LOST_SECONDS = 5.0f;      // sunk or overturned

    constexpr int   MAX_PLAYERS = 4;
    constexpr int   VEHICLE_KINDS = 5;
    constexpr int   VEHICLES = 6;                     // places for vehicles on a site, for any mix of them
    constexpr int   MACHINES = 9;                     // entries of machines()
    constexpr int   MAX_OWNED = 999;                  // of each: what the pool can count
    constexpr float AUTOSAVE_SECONDS = 60.0f;
    constexpr int   BUCKETS = 4, TROWELS = 2;         // on the rack, at most
    constexpr int   WIDE_MOLDS = 1;                   // per site, at most
    constexpr int   MOLDS = 4;                        // at most; a contract says how many it gets
    constexpr int   MAX_SLOTS = 1200;                 // of one building
    constexpr int   MAX_CONTRACTS = 32;               // written by hand
    // CON-09, CON-10: generated contracts
    constexpr int   OFFERS = 4;                       // on the board, per category
    constexpr int   PAY_PANEL = 300, PAY_STOREY = 25; // bulbles; % more for every storey further up
    constexpr int   PLAN_SECONDS = 420, PANEL_SECONDS = 84;        // deadline: once, and per panel
    constexpr int   PAY_ACROSS = 2000, ACROSS_SECONDS = 900;       // more for the plot across the river
    constexpr int   PAY_LAMP = 200, LAMP_SECONDS = 75;             // more for every lamp
    constexpr int   ITEMS_PER_KIND = 12;
    constexpr int   MAX_PANELS = 20;                  // lying around; built-in ones do not count
    constexpr float YARD_HALF = 24.0f, OUTPOST_HALF = 22.5f;   // the fence: meadow, other lands
    constexpr float WORLD_HALF = 100.0f;
    constexpr float LOT_HALF = 16.0f;                 // WLD-10: the parking lot with everything on it, if the site is away
    constexpr int   PAY_FAR = 800, FAR_SECONDS = 240;  // CON-10: for a site that is away
    constexpr float BOG_FLOOR = -1.2f;                // WLD-12: of the pools, not deep enough to drown in
    constexpr int   FAR_CHANCE = 55;                  // % of the worlds in which the site is away from everything else
    constexpr float WATER_LEVEL = -0.8f;

    constexpr unsigned short NET_PORT = 27015;
    constexpr int   SNAPSHOT_HZ = 30;
    constexpr float NET_TIMEOUT = 5.0f;
    constexpr float NET_REJOIN = 20.0f;               // a client that lost the host keeps knocking this long
    constexpr int   NET_DATAGRAM = 1200;              // larger snapshots travel in parts: VPNs and routers drop IP fragments
}
