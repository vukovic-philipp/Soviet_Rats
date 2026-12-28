# Soviet Rats - Game Design Document

Version 0.1 · 2026-12-28

This document is the single source of truth for what the game is. It is written to be worked from by AI agents
as well as people. `AGENTS.md` says how to build and test. This file says what to build.

---

## 0. How to use this document (agents: read first)

1. Every requirement has a stable ID (`MOV-02`, `PRD-07`, ...). Cite IDs in commits, code comments and tests.
   Never renumber. Retire a requirement by striking it through and keeping the ID.
2. Every tunable number lives in section 13 and in `game/sim/tuning.hpp`. Change both together.
   Do not put magic numbers anywhere else.
3. Each requirement has an acceptance check. **H** = verifiable headlessly (`sim_test`, `net_test`). **P** = needs a human playtest. Agents must not report a **P** item as verified.
4. MUST = required for the first playable. SHOULD = expected, may slip. LATER = do not build yet.
5. If code and document disagree, stop and reconcile them in the same change.

## 1. Pitch

2 to 4 rats in Soviet hard hats build prefabricated Khrushchev-era apartment blocks for the **Soviet Onion**,
a fictional state run by and for onion enthusiasts. The state provides the wall molds and a stern telegram.
Everything else is your problem: mix the concrete, reinforce it, pour it, cure it, haul the panel across the
yard and set it into place. Everything is physical, so everything can go wrong.

- Genre: physics co-op construction comedy
- Players: 2-4 online (host + join by IP). Solo is allowed for practice and testing.
- Platform: Windows 10/11 first. Linux keeps building.
- Session: one contract, 10-25 minutes.

**The Soviet Onion is not the USSR.** It is an invented cartoon state. Its emblem is an onion with a
wrench and a trowel. No real flags, emblems, parties, leaders, people or historical events appear anywhere.
The only borrowed idea is the architecture: mass-produced five-storey panel housing.

## 2. Pillars

| ID | Pillar | Means in practice |
|---|---|---|
| P1 | Everything is a thing | Ingredients, tools and panels are physical bodies you can grab, drop, throw and fall under. No inventory. |
| P2 | Two rats beat one rat | Heavy work is faster or only possible together. |
| P3 | Sloppy is funny, not fatal | Bad work lowers pay and quality. It never soft-locks a contract. |
| P4 | Read it from across the yard | Chunky shapes, flat colours, big state changes. |

## 3. Core loop

```
take contract -> read order -> [ load mold with rebar -> mix concrete -> pour -> tamp -> cure -> demold ]
                              -> haul panel -> place in slot -> mortar joints -> state inspection -> pay + rank
```

The bracketed part repeats once per panel. Several panels can be in different stages at once, which is
what gives four rats four jobs.

## 4. The rat

| ID | Requirement | Pri | Check |
|---|---|---|---|
| MOV-01 | Third-person camera orbiting the rat; mouse or right stick. Camera pulls in when a wall is behind it. | MUST | P |
| MOV-02 | Walk, sprint, jump. Character capsule collides with the world and pushes light bodies. | MUST | H |
| MOV-03 | Grab the body under the crosshair within reach; it is pulled toward a hold point in front of the rat. | MUST | H |
| MOV-04 | Each rat contributes a limited carry force. A body too heavy for the holders drags on the ground. | MUST | H |
| MOV-05 | Throw (release with impulse). Rotate held body in 90 degree steps. | MUST | H |
| MOV-06 | A fast or heavy body hitting a rat knocks it flat for a short time. Nobody dies. | SHOULD | H |
| MOV-07 | Fall off the world or press Respawn to return to the spawn point. | MUST | H |
| MOV-08 | Rats are visually distinct by hat colour (red, yellow, blue, green) and a name tag. | MUST | P |
| MOV-09 | Procedural animation: leg swing, body bob, tail sway, arms up while carrying. No skinning. | SHOULD | P |

## 5. Production chain

### 5.1 Ingredients

| Item | Source | Body |
|---|---|---|
| Cement sack | Cement pallet | box, medium |
| Sand scoop | Sand heap | small cube of sand |
| Gravel scoop | Gravel heap | small cube of gravel |
| Water bucket | Water tap (fill an empty bucket) | cylinder |
| Rebar bundle | Rebar rack | long thin box |

Sources are dispensers: interacting with empty paws spawns one item. A cap per item type prevents floods.

### 5.2 Stations

| ID | Requirement | Pri | Check |
|---|---|---|---|
| PRD-01 | **Mixer.** Throwing or dropping an ingredient into the drum adds it to the batch and removes the body. | MUST | H |
| PRD-02 | The mixer sign shows the current batch against the recipe `1 cement : 2 sand : 2 gravel : 1 water`. | MUST | P |
| PRD-03 | Pulling the mixer lever runs the drum for `MIX_SECONDS`. A rat cranking (holding Use) halves the time. | MUST | H |
| PRD-04 | Mix quality = 1 minus the ratio error against the recipe, clamped to [0, 1]. Below `MIX_MIN_QUALITY` the batch is slop: still usable, caps panel quality. | MUST | H |
| PRD-05 | A finished batch fills concrete buckets: put an empty bucket at the spout and it fills. A batch gives one bucket per `RECIPE_ITEMS / BUCKETS_PER_BATCH` ingredients, at least 1 and at most `BUCKETS_PER_BATCH`. | MUST | H |
| PRD-06 | **Mold.** Choose the mold type by using the mold's selector while it is empty. | MUST | H |
| PRD-07 | Drop a rebar bundle into an empty mold to reinforce it. Missing rebar costs `REBAR_PENALTY` quality. | MUST | H |
| PRD-08 | Pouring: drop a full concrete bucket into the mold (or use it on the mold). The fill level rises visibly. The empty bucket comes back. | MUST | H |
| PRD-09 | **Tamping.** While the concrete is wet, rats jumping on it remove air bubbles: `TAMP_PER_JUMP` quality each, up to `TAMP_MAX`. Slop (below `MIX_MIN_QUALITY`) cannot be tamped. Panel quality = 0.8 x mix + tamping - rebar penalty. | MUST | H |
| PRD-10 | **Curing** takes `CURE_SECONDS` after the mold is full. The steam valve next to the mold speeds it up while held. | MUST | H |
| PRD-11 | **Demold.** Using a cured mold ejects the panel as a heavy dynamic body and empties the mold. | MUST | H |
| PRD-12 | Use the scrap bin to destroy a panel or item that is stuck or wrong. Guarantees P3. | MUST | H |

### 5.3 Panel types

Module size: width `PANEL_W`, height `PANEL_H`, thickness `PANEL_T`.

| Type | ID | Concrete (buckets) | Notes |
|---|---|---|---|
| Solid wall | `WALL` | 2 | |
| Window wall | `WINDOW` | 2 | hole for a window |
| Door wall | `DOOR` | 2 | rats can walk through |
| Floor / roof slab | `SLAB` | 2 | `PANEL_W` x `PANEL_W`, lies flat |

### 5.4 Assembly

| ID | Requirement | Pri | Check |
|---|---|---|---|
| ASM-01 | The building plan is a list of slots (type, position, yaw, storey). Unfilled slots show a translucent ghost. | MUST | H |
| ASM-02 | A panel of the right type, released within `SNAP_DIST` and `SNAP_ANGLE` of its slot, snaps in and becomes static. | MUST | H |
| ASM-03 | A slot is only open when the slots supporting it are filled (slab needs the walls below; upper walls need the slab). | MUST | H |
| ASM-04 | **Crane.** A gantry crane over the molds and foundation with a control box: Use starts and stops operating, WASD and Space/Ctrl move the hook, Grab attaches or releases the panel under it, R turns it. | MUST | H |
| ASM-05 | A placed panel is **loose** until mortared: use a mortar trowel (or filled mortar bucket) on it. A loose panel hit hard enough falls out of its slot. | SHOULD | H |
| ASM-06 | Mortared panels are permanent. The contract completes when every slot is filled and mortared. | MUST | H |

## 6. Contract mode

| ID | Requirement | Pri | Check |
|---|---|---|---|
| CON-01 | The host picks a contract in the menu. Each has a plan, a deadline, a minimum average quality, a base pay. | MUST | H |
| CON-02 | A HUD order slip shows remaining panels per type, time left and current average quality. | MUST | P |
| CON-03 | Missing the deadline does not end the contract; pay drops by `LATE_PENALTY_PER_MIN`. | MUST | H |
| CON-04 | Inspection on completion: 0-3 onion stars from quality and time, pay in **bulbles**, a telegram from the Ministry. | MUST | H |
| CON-05 | Campaign progress and best stars are saved on the host. | LATER | - |
| CON-06 | A sandbox "free yard" with every mold and no deadline. | SHOULD | H |

### Contract list

| # | Name | Plan | Deadline | Min quality |
|---|---|---|---|---|
| 1 | Norm No. 1: The Bus Shelter of the People | 3 walls + 1 slab | 10 min | 0.30 |
| 2 | Housing Unit "Little Bulb" | 1 room: door, window, 2 walls, roof | 14 min | 0.40 |
| 3 | Communal Stairwell Block A | 2 rooms side by side, roof | 20 min | 0.50 |
| 4 | Five-Year Plan in One Afternoon | 2 storeys, 2 rooms each | 30 min | 0.55 |

## 7. The yard (level)

One fenced construction yard, `YARD_HALF` metres each way, origin at the centre, +Y up.

- West: raw materials (cement pallet, sand, gravel, water tap, rebar rack)
- Centre-west: mixer
- Centre: two molds with steam valves
- East: foundation with ghost slots, gantry crane spanning it and the molds
- South: rat spawn, contract board hut, scrap bin
- Around: fence, a few finished grey blocks and onion banners as backdrop

## 8. Art direction

| ID | Rule |
|---|---|
| ART-01 | Cartoon, low poly, flat vertex colours. No photo textures. |
| ART-02 | Two-band toon lighting plus a dark outline on objects. |
| ART-03 | Chunky proportions, bevel-free hard shapes, exaggerated rat head, ears, teeth and hat. |
| ART-04 | Palette: concrete greys, warm khaki ground, red/mustard accents, pale blue sky. |
| ART-05 | Every model is generated by `tools/make_assets.py` (Blender). Edit the script, not the `.glb`. |
| ART-06 | Metres. Blender Z-up, exported Y-up. Origin at the base centre for props, at the volume centre for carried bodies. |

## 9. Audio

Synthesised by `tools/make_sounds.py`, original only: grab, drop/thud, splash, mixer running, pour, ding
(cured), clunk (snap), squeak, fanfare, buzzer.

## 10. Controls

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move | WASD | left stick |
| Help on/off | F1 | - |
| Camera | mouse | right stick |
| Jump | Space | A |
| Sprint | Shift | left stick press |
| Grab / release | left mouse | right trigger |
| Throw | right mouse | left trigger |
| Use | E | X |
| Rotate held | R | right shoulder |
| Crane down | Ctrl or C | B |
| Respawn | F5 | back |
| Menu | Esc | start |

## 11. Multiplayer

| ID | Requirement | Pri | Check |
|---|---|---|---|
| NET-01 | Listen server: the host simulates all physics and game rules. Clients send input, never state. | MUST | H |
| NET-02 | UDP, default port `NET_PORT`. Join by IPv4 address. No third-party service. | MUST | H |
| NET-03 | 2-4 players. A fifth is refused with a reason. A version mismatch is refused. | MUST | H |
| NET-04 | Host sends snapshots at `SNAPSHOT_HZ`: rats, bodies, stations, slots, contract. Lost packets are harmless: a snapshot is complete for what it lists. | MUST | H |
| NET-05 | Clients interpolate remote state. The local rat responds immediately (client-side prediction, smoothed correction). | SHOULD | H |
| NET-06 | A disconnect drops whatever that rat held; the game carries on. Timeout `NET_TIMEOUT`. | MUST | H |
| NET-07 | NAT traversal, lobby browser, host migration. | LATER | - |

Internet play needs the host to forward the UDP port or use a virtual LAN.

## 12. Architecture

```
engine/            forked SpaghettiEngine: window, GPU rendering, physics (Jolt), input, assets, audio, sockets
game/sim/          the whole game as a simulation: no window, no GPU, no SDL video. Testable headlessly.
game/net/          wire format, host and client
game/client/       rendering of sim state, camera, HUD, menus, audio cues
tests/             headless tests of engine and sim
tools/             asset and sound generators, setup and build scripts
assets/            generated .glb and .wav, font
```

Invariants (do not break):

- **INV-1** `game/sim` never includes renderer, window or audio headers. It emits events; the client turns them into sound.
- **INV-2** The host's sim is the only authority. Client code never changes rules state.
- **INV-3** The sim runs at a fixed 60 Hz. No wall-clock time inside it.
- **INV-4** Everything on the wire is written and read through `net/wire.hpp`, with bounds checks on read.
- **INV-5** Jolt stays private to the engine.

## 13. Tuning constants

| Name | Value | Unit |
|---|---|---|
| PANEL_W / PANEL_H / PANEL_T | 2.4 / 2.0 / 0.24 | m |
| SLAB_T | 0.2 | m |
| PANEL_MASS | 120 | kg |
| RAT_CARRY_FORCE | 900 | N |
| RAT_WALK / RAT_SPRINT | 3.8 / 6.0 | m/s |
| RAT_JUMP | 5.0 | m/s |
| GRAB_REACH | 1.5 | m |
| MORTAR_REACH | 2.8 | m |
| REACH | 2.2 | m |
| THROW_SPEED | 8 | m/s |
| KNOCK_SPEED / KNOCK_TIME | 5.5 / 1.5 | m/s / s |
| MIX_SECONDS | 8 | s |
| MIX_MIN_QUALITY | 0.5 | - |
| RECIPE_ITEMS | 6 | - |
| MIXER_CAPACITY | 12 | items |
| BUCKETS_PER_BATCH | 4 | - |
| BUCKETS_PER_PANEL | 2 | - |
| ITEMS_PER_KIND / MAX_PANELS | 8 / 20 | - |
| REBAR_PENALTY | 0.25 | - |
| TAMP_PER_JUMP / TAMP_MAX | 0.05 / 0.2 | quality |
| CURE_SECONDS / STEAM_MULTIPLIER | 25 / 2.5 | s / x |
| SNAP_DIST / SNAP_ANGLE | 0.6 / 20 | m / deg |
| LATE_PENALTY_PER_MIN | 0.1 | of base pay |
| CRANE_SPEED / CRANE_LIFT_SPEED | 2.8 / 1.8 | m/s |
| CRANE_HEIGHT / HOOK_MIN / HOOK_MAX | 7.2 / 0.5 / 6.8 | m |
| CRANE_GRAB_RADIUS | 1.4 | m |
| NET_PORT | 27015 | UDP |
| SNAPSHOT_HZ | 30 | Hz |
| NET_TIMEOUT | 5 | s |
| YARD_HALF | 24 | m |

## 14. Milestones

| M | Deliverable | Depends on | Done when |
|---|---|---|---|
| M0 | This document | - | pushed |
| M1 | Engine builds and runs its tests on Windows | M0 | `tools\build.ps1` succeeds, tests pass |
| M2 | Generated models and sounds | M0 | every asset named in code exists |
| M3 | Sim: rat, grabbing, production chain, assembly | M1 | PRD and ASM **H** checks pass |
| M4 | Networking | M3 | host + 3 clients in a loopback test |
| M5 | Contracts, HUD, menu, audio | M3, M4 | CON **H** checks pass; a scripted run completes contract 1 |
| M6 | Packaging and docs | M5 | fresh clone builds from the README |

## 15. Out of scope

Character skinning, voice chat, matchmaking, destructible concrete fracture, interior furnishing,
utilities (plumbing, wiring), console ports.

## 16. Status (2026-12-28)

Implemented: every MUST and SHOULD requirement above. CON-05 and NET-07 (LATER) are not.
**H** checks live in `tests/sim_test.cpp` and `tests/net_test.cpp`. No **P** check has been done by a human.

## 17. Open questions for playtesting (P)

- Is `RAT_CARRY_FORCE` right: should one rat be able to drag a panel at all?
- Is curing long enough to force parallel work, short enough not to bore?
- Is the crane fun for the operator, or should it move faster?
- Is tamping by jumping readable without a tutorial?
