# Working on Soviet Rats

Read `docs/GDD.md` first: requirement IDs, constants and invariants live there.

## Commands (PowerShell, repository root)

    powershell -ExecutionPolicy Bypass -File tools\setup_windows.ps1   # once: local toolchain into .deps\
    powershell -ExecutionPolicy Bypass -File tools\build.ps1           # configure, build, run all tests
    build\bin\SovietRats.exe                                           # play
    build\bin\sim_test.exe                                             # game rules, headless

Automated checks without a visible window:

    build\bin\SovietRats.exe --screenshot shot.bmp --view site         # menu | yard | site | crane
    build\bin\SovietRats.exe --host 2 --seconds 10
    build\bin\SovietRats.exe --join 127.0.0.1 --seconds 5 --screenshot join.bmp

Look at a screenshot after any change to rendering, HUD or assets.

## Map

| Path | Holds |
|---|---|
| `engine/` | forked SpaghettiEngine (renderer, physics, input, audio, sockets) |
| `game/sim/state.hpp` | replicated state: plain data |
| `game/sim/rules.cpp` | yard layout, shapes, contracts, snapping, interaction, movement (shared by host and client) |
| `game/sim/sim.cpp` | authoritative simulation |
| `game/sim/tuning.hpp` | every tunable number |
| `game/net/` | wire format, host, client, prediction |
| `game/client/` | menu, camera, drawing, HUD, sound |
| `tools/make_assets.py`, `tools/make_sounds.py` | generate everything in `assets/` |

## Rules

- A new field in `GameState` must also be added to `write_state` / `read_state` and bump `PROTOCOL_VERSION`.
- A new station needs: collision in `build_level`, a model in `make_assets.py`, its name in `MODELS`
  (`client/scene.cpp`), drawing in `draw_stations`, and a test.
- Panel openings are defined twice and must match: `prop_shape` (rules.cpp) and `panels()` (make_assets.py).
- Regenerate models: `blender --background --factory-startup --python tools\make_assets.py`
- A human does the playtesting. Never report a **P** check as verified.
