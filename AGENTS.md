# Working on Soviet Rats

Read `docs/GDD.md` first: requirement IDs, constants and invariants live there.

## Commands (PowerShell, repository root)

    powershell -ExecutionPolicy Bypass -File tools\setup_windows.ps1   # once: local toolchain into .deps\
    powershell -ExecutionPolicy Bypass -File tools\build.ps1           # configure, build, run all tests
    build\bin\SovietRats.exe                                           # play
    build\bin\sim_test.exe                                             # game rules, headless; "sim_test 0 4" runs a quarter
    tools\build.ps1 -BuildDir build_dev                                # when build\ is in use by a running game

## Commands (Linux, repository root)

    tools/build.sh                                                      # configure, build, run all tests (enters nix develop itself)
    tools/build.sh --build-dir build_dev                                # when build/ is in use by a running game
    build/bin/SovietRats                                                # same flags as below, without .exe

Automated checks without a visible window:

    build\bin\SovietRats.exe --screenshot shot.bmp --view site         # menu | yard | site | crane | eyes | cab | seat | haul | truck | cargo | mold | river | hill | dacha | grave | invite | beacon | road | container | sound
    build\bin\SovietRats.exe --host 2 --seconds 10
    build\bin\SovietRats.exe --join 127.0.0.1 --seconds 5 --screenshot join.bmp

Look at a screenshot after any change to rendering, HUD or assets.

## Map

| Path | Holds |
|---|---|
| `engine/` | forked SpaghettiEngine (renderer, physics, input, audio, sockets) |
| `game/sim/state.hpp` | replicated state: plain data |
| `game/sim/rules.cpp` | yard layout, shapes, contracts, snapping, interaction, movement (shared by host and client) |
| `game/sim/terrain.cpp` | height of the land, river, trees, fence: shared, deterministic |
| `game/sim/sim.cpp` | authoritative simulation: rats, pulls (paws and cables), stations, deaths |
| `game/sim/vehicles.cpp` | cable, mobile crane, cement truck, excavator, cargo truck |
| `game/sim/tuning.hpp` | every tunable number |
| `game/net/` | wire format, host, client, finding yards, prediction |
| `engine/src/portmap.cpp` | asks the router to open the port (UPnP); tested against a pretend router in `net_test` |
| `game/client/` | menu, camera, drawing, HUD, sound |
| `tools/make_assets.py`, `tools/make_sounds.py` | generate everything in `assets/` |

## Rules

- A new field in `GameState` must also be added to `write_state` / `read_state` and bump `PROTOCOL_VERSION`.
- A new static thing needs: a model in `make_assets.py`, `place(...)` in `build_level` (its hitbox is the model),
  its name in `MODELS` (`client/scene.cpp`), drawing in `draw_stations`, and a test.
- Static and kinematic bodies use the model's mesh; dynamic ones use boxes that must match the model
  (`prop_shape`, `vehicle_shape`). Call `set_assets` before building a world.
- Model parts must touch each other: `make_assets.py` lists floating parts and fails.
- Ground is not flat: use `ground_height(x, z)`, never y = 0, outside the levelled yard.
- Move held or hanging things only through `apply_pulls`; do not set their velocity.
- Panel openings are defined twice and must match: `prop_shape` (rules.cpp) and `panels()` (make_assets.py).
- Regenerate models: `blender --background --factory-startup --python tools\make_assets.py`
- Play sounds only through `play` and `loop` in `client/app.cpp`, with the volume category they belong to.
- A human does the playtesting. Never report a **P** check as verified.
