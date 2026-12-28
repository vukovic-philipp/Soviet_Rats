# Soviet Rats - Game Design Document

Version 0.2 · 2026-12-28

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
- View: first person, from the rat's eyes, on foot and at the wheel.
- Session: one contract, 10-25 minutes.

**The Soviet Onion is not the USSR.** It is an invented cartoon state. Its emblem is an onion with a
wrench and a trowel. No real flags, emblems, parties, leaders, people or historical events appear anywhere.
The only borrowed idea is the architecture: mass-produced five-storey panel housing.

## 2. Pillars

| ID | Pillar | Means in practice |
|---|---|---|
| P1 | Everything is a thing | Ingredients, tools and panels are physical bodies you can grab, drop, throw and fall under. No inventory. |
| P2 | Two rats beat one rat | Heavy work is faster or only possible together. |
| P3 | Sloppy is funny, never final | Bad work and dead rats lower pay and quality. They never soft-lock a contract. |
| P5 | Weight is real | Things hang, drag, swing and topple from where they are held. |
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
| MOV-01 | First-person camera in the rat's eyes; mouse or right stick. Own paws are visible while holding something. A dead rat sees its remains from outside. | MUST | P |
| MOV-02 | Walk, sprint, jump. Character capsule collides with the world and pushes light bodies. | MUST | H |
| MOV-03 | Grab the body under the crosshair at the exact point aimed at (near misses count); that point is pulled towards the paws. | MUST | H |
| MOV-04 | Each rat pulls with a limited force at its grip, plus a small wrist torque against tipping. The rest of the thing obeys gravity: a bar held at one end drags the other, a panel needs two rats. The load slows its holders. | MUST | H |
| MOV-05 | Throw (release with impulse). Rotate held body in 90 degree steps. | MUST | H |
| MOV-06 | A fast or heavy body hitting a rat knocks it flat for a short time. What kills is in section 7b. | SHOULD | H |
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
| ASM-04 | **Crane.** A gantry over the molds and foundation with a control box: Use starts and stops operating, WASD and Space/Ctrl move the hook, Grab hooks or releases, R steers the load by quarter turns. Loads swing on a cable. Every thing has lifting points: the middle one carries it level, the ones at the edges lift only that side. Rats can guide a hanging load by paw. | MUST | H |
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
| 5 | Dacha for the Deputy Onion | 1 room on the plot across the river | 30 min | 0.45 |
| 6 | Free Yard (CON-06) | plan of contract 4 | none | - |

## 7. The yard (level)

A levelled, fenced construction yard, `YARD_HALF` metres each way, origin at the centre, +Y up, in the middle of a
hilly landscape of `WORLD_HALF` metres each way.

- West: raw materials (cement pallet, sand, gravel, water tap, rebar rack)
- Centre-west: mixer
- Centre: two molds with steam valves
- East: foundation with ghost slots, gantry crane spanning it and the molds
- South: rat spawn, contract board hut, scrap bin
- North: vehicle parking
- Gates: east (road), west, south

| ID | Requirement | Pri | Check |
|---|---|---|---|
| WLD-01 | Hills, a crag and rising ground at the edge of the world, from one deterministic height function. Collision and drawing use the same mesh. | MUST | H |
| WLD-02 | Trees, rocks, bushes and grass; trunks and rocks are solid. | SHOULD | P |
| WLD-03 | A river deep enough to drown in, with a current, crossed by a bridge that carries the vehicles. The road leads over it to a quarry with sand and gravel heaps, and to a second building plot. | MUST | H |

## 7a. Vehicles

| ID | Requirement | Pri | Check |
|---|---|---|---|
| VEH-01 | Wheeled or tracked physics vehicles, one driver each, first person in an open cab. Throw switches between driving and the tool. | MUST | H |
| VEH-02 | **Mobile crane.** Boom swings, luffs and extends; same cable and hooking as ASM-04; the chassis feels the load. | MUST | H |
| VEH-03 | **Cement truck.** A second mixer with `TRUCK_CAPACITY`; loaded through the hopper at the back by paw or excavator. | MUST | H |
| VEH-04 | Its chute swings and pours straight into a mold or bucket below. | MUST | H |
| VEH-05 | **Excavator.** Digs `DIG_SCOOPS` scoops from a sand or gravel heap and dumps them into a drum or on the ground. Its bucket shoves things. | MUST | H |
| VEH-06 | A sunk or overturned vehicle returns to its parking spot; the driver can have it towed any time (Respawn). | MUST | H |
| VEH-07 | Digging into the terrain itself, felling trees. | LATER | - |

## 7b. Death

| ID | Requirement | Pri | Check |
|---|---|---|---|
| DTH-01 | Things of `KILL_MASS` or more that hit a rat at `KILL_SPEED` crush it; lighter ones need `KILL_LIGHT_SPEED`. Openings are real: a door panel can fall around you. | MUST | H |
| DTH-02 | A vehicle or the excavator bucket hitting a rat at `KILL_SPEED` kills it. Riding along does not. | MUST | H |
| DTH-03 | Landing faster than `FALL_KNOCK` flattens, faster than `FALL_KILL` kills. | MUST | H |
| DTH-04 | Under water breath lasts `DROWN_SECONDS`. | MUST | H |
| DTH-05 | Standing in the running mixer kills. | SHOULD | H |
| DTH-06 | A dead rat drops everything and is replaced at the spawn after `RESPAWN_SECONDS`, with an obituary. | MUST | H |
| DTH-07 | Every death costs `FUNERAL_COST` of the pay, at most `FUNERAL_MAX`. | MUST | H |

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
(cured), clunk (snap), squeak, fanfare, buzzer, splat, dig, engine.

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
| Hook / bucket down | Ctrl or C | B |
| Vehicle tool on/off | right mouse | left trigger |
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
| RAT_CARRY_FORCE | 700 | N |
| RAT_WRIST / RAT_WRIST_PANEL | 30 / 150 | Nm |
| RAT_EYE | 0.35 | m above the character position |
| RAT_WALK / RAT_SPRINT | 3.8 / 6.0 | m/s |
| RAT_JUMP | 5.0 | m/s |
| GRAB_REACH / GRIP_BREAK | 1.9 / 1.8 | m |
| HOLD_NEAR / HOLD_FAR | 0.7 / 1.4 | m |
| MORTAR_REACH | 2.8 | m |
| REACH | 2.2 | m |
| THROW_SPEED | 8 | m/s |
| KNOCK_SPEED / KNOCK_TIME | 5.5 / 1.5 | m/s / s |
| KILL_MASS / KILL_SPEED | 40 / 2.2 | kg / m/s |
| KILL_LIGHT_MASS / KILL_LIGHT_SPEED | 8 / 10.5 | kg / m/s |
| FALL_KNOCK / FALL_KILL | 7.5 / 10.5 | m/s |
| DROWN_SECONDS / RESPAWN_SECONDS | 4 / 6 | s |
| FUNERAL_COST / FUNERAL_MAX | 0.05 / 0.5 | of pay |
| MIX_SECONDS | 8 | s |
| MIX_MIN_QUALITY | 0.5 | - |
| RECIPE_ITEMS | 6 | - |
| MIXER_CAPACITY | 12 | items |
| BUCKETS_PER_BATCH | 4 | - |
| BUCKETS_PER_PANEL | 2 | - |
| ITEMS_PER_KIND / MAX_PANELS | 12 / 20 | - |
| REBAR_PENALTY | 0.25 | - |
| TAMP_PER_JUMP / TAMP_MAX | 0.05 / 0.2 | quality |
| CURE_SECONDS / STEAM_MULTIPLIER | 25 / 2.5 | s / x |
| SNAP_DIST / SNAP_ANGLE | 0.6 / 20 | m / deg |
| LATE_PENALTY_PER_MIN | 0.1 | of base pay |
| CRANE_SPEED / CRANE_LIFT_SPEED | 2.8 / 1.8 | m/s |
| CRANE_HEIGHT / CRANE_TIP | 7.2 / 7.0 | m |
| CRANE_GRAB_RADIUS | 1.4 | m |
| ROPE_MIN / ROPE_MAX / CABLE_FORCE | 0.6 / 11 / 6000 | m / m / N |
| DRIVE_SPEED / DIGGER_SPEED | 9 / 3.5 | m/s |
| BOOM_MIN / BOOM_MAX / BOOM_LOW / BOOM_HIGH | 4.5 / 9 / 0.12 / 1.25 | m / rad |
| BOOM_SLEW / BOOM_LUFF / BOOM_TELESCOPE | 0.55 / 0.35 / 1.2 | rad/s / rad/s / m/s |
| DIG_REACH_MIN / MAX / DIG_LOW / HIGH | 2.1 / 4.0 / -0.3 / 3.2 | m |
| DIG_SPEED / DIG_SWING / DIG_SCOOPS | 1.6 / 0.9 / 4 | m/s / rad/s / - |
| TRUCK_CAPACITY / POUR_SECONDS | 24 / 1.2 | items / s |
| VEHICLE_LOST_SECONDS | 5 | s |
| NET_PORT | 27015 | UDP |
| SNAPSHOT_HZ | 30 | Hz |
| NET_TIMEOUT | 5 | s |
| YARD_HALF / WORLD_HALF | 24 / 100 | m |
| WATER_LEVEL | -0.8 | m |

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

Implemented: every MUST and SHOULD requirement above. CON-05, NET-07 and VEH-07 (LATER) are not.
**H** checks live in `tests/sim_test.cpp` and `tests/net_test.cpp`. No **P** check has been done by a human.

## 17. Open questions for playtesting (P)

- Is `RAT_CARRY_FORCE` right? One rat can drag a panel by one side, slowly.
- Is curing long enough to force parallel work, short enough not to bore?
- Do KILL_SPEED and the funeral cost make death funny or annoying?
- Can two rats steer a panel into its slot by paw, or does it need more help lining up?
- Is the excavator worth driving compared to carrying sand by paw?
- Is the crane fun for the operator, or should it move faster?
- Is tamping by jumping readable without a tutorial?
