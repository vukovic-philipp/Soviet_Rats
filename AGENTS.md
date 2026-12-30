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

    build\bin\SovietRats.exe --screenshot shot.bmp --view site         # menu | yard | site | mixer | mixing | fleet | titan | titan_cab | crane | eyes | cab | seat | haul | truck | cargo | digger | mold | steam | tap | river | hill | dacha | grave | invite | beacon | road | rats | bureau | computer | contracts | paper | packing | machines | pool | shop | wide | stairs | tundra | steppe | large | gigantic | order | order2 | climb | crash | container | sound | rack | driver | exhaust | smoke | cigarettes | sick | mortar | mud | lamps | cables | plug | canal | drill | settings | game | picture | keys | language | controls | signed | inspection | obituary | play | new | load | slot | join
                                                                       # map | lot | away | on_the_road | around: a generated world; choose it with --land meadow|tundra|steppe|city|bog --seed n
                                                                       # --lang en|de|fr|ru|ro
    build\bin\SovietRats.exe --host 2 --seconds 10                      # on the site of contract 2; --host alone goes on with the newest playthrough
    build\bin\SovietRats.exe --join 127.0.0.1 --seconds 5 --screenshot join.bmp

Look at a screenshot after any change to rendering, HUD or assets.

## Map

| Path | Holds |
|---|---|
| `engine/` | forked SpaghettiEngine (renderer, physics, input, audio, sockets) |
| `game/sim/state.hpp` | replicated state: plain data |
| `game/sim/rules.cpp` | level contents (`level_things`), shapes, snapping, interaction, movement (shared by host and client) |
| `game/sim/lands.cpp` | the lands, `World`, and the maps drawn by hand |
| `game/sim/worldgen.cpp` | generated worlds: yards, sites, roads, relief, plants, all from a number; `dice.hpp` rolls |
| `game/sim/contracts.cpp` | the contracts written by hand, categories, what rests on what |
| `game/sim/orders.cpp` | generated contracts: plans, names, telegrams, pay; which are on offer |
| `game/sim/terrain.cpp` | height of each land, river, trees, fence: shared, deterministic |
| `game/sim/sim.cpp` | authoritative simulation: rats, pulls (paws and cables), stations, deaths, loading a level (`sim_load`) |
| `game/sim/bureau.cpp` | the computer: its pages, buying, packing and signing |
| `game/sim/save.cpp` | a playthrough as text and back |
| `game/sim/damage.cpp` | crash damage and collapse |
| `game/sim/mortar.cpp` | the mortar tub, flinging mortar, the joints of panels |
| `game/sim/power.cpp` | lamps, cables (path, length, plugs, pins), drilled canals, the main switch, shocks |
| `game/sim/vehicles.cpp` | cables, cranes (`is_crane`: the mobile and the ultra heavy one), cement truck, excavator, cargo truck |
| `game/sim/tuning.hpp` | every tunable number |
| `game/net/` | wire format, host, client, finding yards, prediction |
| `engine/src/portmap.cpp` | asks the router to open the port (UPnP); tested against a pretend router in `net_test` |
| `game/client/` | menu, settings, camera, drawing, HUD, sound |
| `game/client/ui.cpp` | the look of the interface: colours, cards, ribbons, keys, bars, icons; `hud.cpp` puts them together |
| `game/client/lang.cpp` | all translations |
| `game/client/settings.cpp` | the settings, their file format, key bindings, keys in texts (`settings_test`) |
| `game/client/userdata.cpp` | the `userData` folder: `settings.cfg` and `Playtroughs/*.sav` |
| `engine/include/spaghetti/animation.hpp` | skeletons, clips, blending (no GPU; `animation_test`); the rat's rig and clips are made by `rat()` in `make_assets.py` |
| `art/vehicles/*.blend` | the source of all vehicle models, one file per vehicle; `wheel.blend` is shared |
| `art/site/*.blend` | parts of the building site, the small mixer |
| `tools/export_models.py` | `art/**/*.blend` to `assets/models/*.glb` |
| `tools/make_assets.py`, `tools/make_sounds.py` | generate the models without a `.blend`, and all sounds |

## Rules

- A new field in `GameState` must also be added to `write_state` / `read_state` and bump `PROTOCOL_VERSION`.
- A new field that must survive leaving the game also goes into `save.cpp` (write and parse, with limits) and `test_saves`.
- Runs with `--seconds` or `--screenshot` do not touch the player's files; give them `--user-data <folder>` to test saving.
- A new static thing needs: a model (a `.blend`, see below), an entry in `level_things` (its hitbox is the model; it is drawn from the same list),
  its name in `MODELS` (`client/scene.cpp`), and a test.
- Static and kinematic bodies use the model's mesh; dynamic ones use boxes that must match the model
  (`prop_shape`, `vehicle_shape`). Call `set_assets` before building a world.
- Model parts must touch each other: `make_assets.py` and `export_models.py` list floating parts and fail.
- Ground is not flat: use `ground_height(world, x, z)`, never y = 0, outside the levelled yard.
- Places differ per world: use `world_of(state)` and `base_of(state)`, not the `yard::` constants (those are the hand-drawn meadow's).
- If the site is away, everything in `Base` is on the parking lot (`parking_lot` in `worldgen.cpp`); only the foundation and what belongs to it is at `Contract::site` (WLD-10).
- What a seed stands for must not change either: a change in `worldgen.cpp` that moves anything needs new contract numbers (pinned in `sim_test`).
- Contracts and machines are numbered by their index: append to `make_contracts` and `machines()`, never reorder.
- Ask `contract_at(id)` for a contract, not `contracts()[id]`: numbers of generated ones are huge, keep them in 32 bits.
- What the number of a generated contract stands for must not change (`orders.cpp`, pinned in `sim_test`): saved sites depend on it.
- The index of a vehicle is its parking place, not its kind: ask `Vehicle::kind`, and expect several of a kind.
- A vehicle may be absent (`Vehicle::model == 0`): skip it. Its abilities come from `boom_max(v)`, `drum_capacity(v)`, ..., not from `tune::`.
- Move held or hanging things only through `apply_pulls`; do not set their velocity (only `damage.cpp` does, for a load that broke through).
- Panel openings are defined twice and must match: `prop_shape` (rules.cpp) and `panels()` (make_assets.py); the same goes for the stairs and the stairwell (`art/site/stairs.blend`).
- Blender is the main source of models (ART-05). If Blender is available, on the command line or through its MCP server, make new
  and reworked models there and save them under `art/`; take a model's code out of `make_assets.py` when it moves. Never edit a `.glb`.
- In a `.blend`, each empty without a parent is one model: its name is the `.glb`, its origin and axes are the model's (forward is Blender's +Y),
  the meshes parented to it are the parts. Where the empty stands is free. The collection `preview` is not exported. Use the palette materials in the file.
- Export: `blender --background --factory-startup --python tools\export_models.py` (append `-- mobile_crane wheel` for only those files).
- Shapes and joints in code must match the `.blend`: `vehicle_shape`, `BOOM_PIVOT` and the like (rules), `draw_crane` and `draw_vehicles` (scene.cpp).
- Regenerate the other models: `blender --background --factory-startup --python tools\make_assets.py` (append `-- rat items` to make only those sections of `main()`)
- Play sounds only through `play` and `loop` in `client/app.cpp`, with the volume category they belong to.
- Every text a player reads goes through `tr("...")`, or `trn(n, "%d wall", "%d walls")` if it counts something, and gets a line
  in `client/lang.cpp` for every language; `lang_test` finds the missing ones. The sim and the network only know English.
  Draw it with `text_in` / `centred_in` / `paragraph` where space is limited: other languages are longer.
- Draw the interface with the blocks and colours of `client/ui.hpp`. Keys in texts are written `[E]`: `rich`, `rich_at` and `label` draw them as keys.
- A human does the playtesting. Never report a **P** check as verified.
