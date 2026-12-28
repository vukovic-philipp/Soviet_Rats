#pragma once
// Every tunable number of the game. Mirrors docs/GDD.md section 13: change both together.
namespace rats::tune {
    constexpr float PANEL_W = 2.4f, PANEL_H = 2.0f, PANEL_T = 0.24f;
    constexpr float SLAB_T = 0.2f;
    constexpr float SLAB_W = PANEL_W + PANEL_T;       // reaches the middle of the walls below
    constexpr float PANEL_MASS = 120.0f;
    constexpr float MOLD_MASS = 160.0f;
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
    constexpr float MORTAR_REACH = 2.8f;
    constexpr float THROW_SPEED = 8.0f;
    constexpr float KNOCK_SPEED = 5.5f;
    constexpr float KNOCK_TIME = 1.5f;

    constexpr float RESPAWN_SECONDS = 6.0f;
    constexpr float KILL_MASS = 40.0f, KILL_SPEED = 2.2f;          // heavy things
    constexpr float KILL_LIGHT_MASS = 8.0f, KILL_LIGHT_SPEED = 10.5f;
    constexpr float FALL_KNOCK = 7.5f, FALL_KILL = 10.5f;          // landing speed: 2.9 m and 5.6 m
    constexpr float DROWN_SECONDS = 4.0f;
    constexpr float FUNERAL_COST = 0.05f, FUNERAL_MAX = 0.5f;      // of the pay, per dead rat

    constexpr float MIX_SECONDS = 8.0f;
    constexpr float MIX_MIN_QUALITY = 0.5f;
    constexpr int   BUCKETS_PER_BATCH = 4;
    constexpr int   RECIPE_ITEMS = 6;                 // 1 cement + 2 sand + 2 gravel + 1 water
    constexpr int   BUCKETS_PER_PANEL = 2;
    constexpr float REBAR_PENALTY = 0.25f;
    constexpr float TAMP_PER_JUMP = 0.05f, TAMP_MAX = 0.2f;
    constexpr float CURE_SECONDS = 25.0f, STEAM_MULTIPLIER = 2.5f;

    constexpr float SNAP_DIST = 0.6f, SNAP_ANGLE_DEG = 20.0f;
    constexpr float LATE_PENALTY_PER_MIN = 0.1f;

    constexpr float CRANE_LIFT_SPEED = 1.8f;
    constexpr float ROPE_MIN = 0.6f, ROPE_MAX = 11.0f;
    constexpr float CABLE_FORCE = 6000.0f;
    constexpr float CRANE_GRAB_RADIUS = 1.4f;

    constexpr float DRIVE_SPEED = 9.0f, DIGGER_SPEED = 3.5f;
    constexpr float BOOM_MIN = 4.5f, BOOM_MAX = 9.0f, BOOM_LOW = 0.12f, BOOM_HIGH = 1.25f;
    constexpr float BOOM_SLEW = 0.55f, BOOM_LUFF = 0.35f, BOOM_TELESCOPE = 1.2f, BOOM_SLEW_ACCEL = 0.6f;
    constexpr float DIG_REACH_MIN = 2.1f, DIG_REACH_MAX = 4.0f, DIG_LOW = -0.3f, DIG_HIGH = 3.2f;
    constexpr float DIG_SPEED = 1.6f, DIG_SWING = 0.9f;
    constexpr int   DIG_SCOOPS = 4;
    constexpr int   TRUCK_CAPACITY = 24;
    constexpr float HOPPER_RADIUS = 1.1f;             // around the hopper, things fall in
    constexpr float POUR_SECONDS = 1.2f;
    constexpr float VEHICLE_LOST_SECONDS = 5.0f;      // sunk or overturned

    constexpr int   MAX_PLAYERS = 4;
    constexpr int   VEHICLES = 4;
    constexpr int   ITEMS_PER_KIND = 12;
    constexpr int   MAX_PANELS = 20;
    constexpr float YARD_HALF = 24.0f;                // the fence
    constexpr float WORLD_HALF = 100.0f;
    constexpr float WATER_LEVEL = -0.8f;

    constexpr unsigned short NET_PORT = 27015;
    constexpr int   SNAPSHOT_HZ = 30;
    constexpr float NET_TIMEOUT = 5.0f;
    constexpr float NET_REJOIN = 20.0f;               // a client that lost the host keeps knocking this long
    constexpr int   NET_DATAGRAM = 1200;              // larger snapshots travel in parts: VPNs and routers drop IP fragments
}
