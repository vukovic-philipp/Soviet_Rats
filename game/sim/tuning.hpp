#pragma once
// Every tunable number of the game. Mirrors docs/GDD.md section 13: change both together.
namespace rats::tune {
    constexpr float PANEL_W = 2.4f, PANEL_H = 2.0f, PANEL_T = 0.24f;
    constexpr float SLAB_T = 0.2f;
    constexpr float SLAB_W = PANEL_W + PANEL_T;       // reaches the middle of the walls below
    constexpr float PANEL_MASS = 120.0f;

    constexpr float RAT_CARRY_FORCE = 900.0f;         // N per holder
    constexpr float RAT_WALK = 3.8f, RAT_SPRINT = 6.0f, RAT_JUMP = 5.0f;
    constexpr float RAT_RADIUS = 0.28f, RAT_HEIGHT = 1.0f;
    constexpr float RAT_FEET = 0.45f;                 // feet are this far below the character position
    constexpr float REACH = 2.2f;                     // stations
    constexpr float GRAB_REACH = 1.5f;                // from the rat's chest to the nearest point of a thing
    constexpr float MORTAR_REACH = 2.8f;
    constexpr float THROW_SPEED = 8.0f;
    constexpr float KNOCK_SPEED = 5.5f;
    constexpr float KNOCK_TIME = 1.5f;

    constexpr float MIX_SECONDS = 8.0f;
    constexpr float MIX_MIN_QUALITY = 0.5f;
    constexpr int   BUCKETS_PER_BATCH = 4;
    constexpr int   RECIPE_ITEMS = 6;                 // 1 cement + 2 sand + 2 gravel + 1 water
    constexpr int   MIXER_CAPACITY = 12;
    constexpr int   BUCKETS_PER_PANEL = 2;
    constexpr float REBAR_PENALTY = 0.25f;
    constexpr float TAMP_PER_JUMP = 0.05f, TAMP_MAX = 0.2f;
    constexpr float CURE_SECONDS = 25.0f, STEAM_MULTIPLIER = 2.5f;

    constexpr float SNAP_DIST = 0.6f, SNAP_ANGLE_DEG = 20.0f;
    constexpr float LATE_PENALTY_PER_MIN = 0.1f;

    constexpr float CRANE_SPEED = 2.8f, CRANE_LIFT_SPEED = 1.8f;
    constexpr float CRANE_HEIGHT = 7.2f, CRANE_HOOK_MIN = 0.5f, CRANE_HOOK_MAX = 6.8f;
    constexpr float CRANE_GRAB_RADIUS = 1.4f;

    constexpr int   MAX_PLAYERS = 4;
    constexpr int   ITEMS_PER_KIND = 8;
    constexpr int   MAX_PANELS = 20;
    constexpr float YARD_HALF = 24.0f;

    constexpr unsigned short NET_PORT = 27015;
    constexpr int   SNAPSHOT_HZ = 30;
    constexpr float NET_TIMEOUT = 5.0f;
}
