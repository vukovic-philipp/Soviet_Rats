# Soviet Rats - Game Design Document

Version 0.19 · 2026-12-30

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
- Players: 2-4 online (host + join by address, or pick a yard on the same network). Solo is allowed for practice and testing.
- Platform: Windows 10/11 first. Linux keeps building.
- View: first person, from the rat's eyes, on foot; third person at the wheel.
- Session: one contract: 10-30 minutes for small and medium ones, an hour or more for a large one, many evenings for a gigantic one.

**The Soviet Onion is not the USSR.** It is an invented cartoon state. Its emblem is an onion with a
wrench and a trowel. No real flags, emblems, parties, leaders, people or historical events appear anywhere.
The only borrowed idea is the architecture: mass-produced five-storey panel housing.

## 2. Pillars

| ID | Pillar | Means in practice |
|---|---|---|
| P1 | Everything is a thing | Ingredients, tools and panels are physical bodies you can grab, drop, throw and fall under. No inventory. |
| P2 | Two rats beat one rat | Heavy work is faster or only possible together. |
| P3 | Sloppy is funny, never final | Bad work and dead rats lower pay and quality. They never soft-lock a contract. |
| P4 | Read it from across the yard | Chunky shapes, flat colours, big state changes. |
| P5 | Weight is real | Things hang, drag, swing and topple from where they are held. |

## 3. Core loop

```
bureau: choose and sign a contract (BUR) -> site is loaded -> read order -> [ load mold with rebar -> mix concrete -> pour -> tamp -> cure -> demold ]
                              -> haul panel -> place in slot -> fling mortar into the joints -> hang lamps, run cables, power on (ELE) -> state inspection -> pay + stars
                              -> back to the bureau
```

The bracketed part repeats once per panel. Several panels can be in different stages at once, which is
what gives four rats four jobs.

## 3a. The bureau

Contract mode starts in a site container that serves as the bureau: two-tone walls, a carpet on the wall, the Great Onion
between two banners, a samovar, a radiator, a locked door, and a desk with an old computer.

| ID | Requirement | Pri | Check |
|---|---|---|---|
| BUR-01 | Hosting starts in the bureau (`BUREAU` level). It is closed on all sides; the door is locked and buzzes. Nobody can leave it except by signing a contract. | MUST | H |
| BUR-02 | One rat at a time sits down at the computer (Use). Its page CONTRACTS (BUR-05) lists them by category, the new ones of CON-09 first, with place, plan, pay and best stars: up/down moves within a category, left/right changes it. Everybody else sees which contract is being looked at. Guests may choose and sign too. | MUST | H (rules), P (readable) |
| BUR-03 | Use takes out the paper of the selected contract with order, panels, concrete, deadline, quality and pay. Throw puts it back. | MUST | H (rules), P (looks) |
| BUR-05 | The computer has a front page with three entries: **contracts** (BUR-02), **motor pool** (SHOP-03) and **motor shop** (SHOP-04). Use opens, Throw goes back a page and, from the front page, stands up. | MUST | H (rules), P (readable) |
| BUR-04 | Use on the paper opens the packing list (LOAD-01); Use on its last line signs. After `SIGN_SECONDS` the site of the contract is loaded for everybody. | MUST | H |

## 4. The rat

| ID | Requirement | Pri | Check |
|---|---|---|---|
| MOV-01 | On foot, a first-person camera in the rat's eyes; mouse or right stick. Own paws are visible while holding something. A dead rat sees its remains from outside. Vehicles: VEH-01. | MUST | P |
| MOV-02 | Walk, sprint, jump. Character capsule collides with the world and pushes light bodies. | MUST | H |
| MOV-03 | Grab the body under the crosshair at the exact point aimed at (near misses count); that point is pulled towards the paws. | MUST | H |
| MOV-04 | Each rat pulls with a limited force at its grip, plus a small wrist torque against tipping. The rest of the thing obeys gravity: a bar held at one end drags the other, a panel needs two rats. The load slows its holders. | MUST | H |
| MOV-05 | Throw (release with impulse). Rotate held body in 90 degree steps. | MUST | H |
| MOV-06 | A fast or heavy body hitting a rat knocks it flat for a short time. What kills is in section 7b. | SHOULD | H |
| MOV-07 | Fall off the world or press Respawn to return to the spawn point. | MUST | H |
| MOV-08 | Rats are visually distinct by hat colour (red, yellow, blue, green) and a name tag. | MUST | P |
| MOV-09 | The rat is one skinned model with 21 joints. Clips: idle, walk, run, air, sit, lie, cheer; carry and work play on the arms alone while the legs go on. Clips fade into each other, the feet keep pace with the ground, the head looks where the player looks. | SHOULD | T: animation_test, P |

## 5. Production chain

### 5.1 Ingredients

| Item | Source | Body |
|---|---|---|
| Cement sack | Cement pallet | box, medium |
| Sand scoop | Sand heap | small cube of sand |
| Gravel scoop | Gravel heap | small cube of gravel |
| Water bucket | Water tap (fill an empty bucket from the tool rack) | box, small |
| Rebar bundle | Rebar rack | long thin box |

The pallet, the heaps and the rack are dispensers: interacting with empty paws spawns one item, at most `ITEMS_PER_KIND` of
a kind at a time. Buckets (up to `BUCKETS`) and trowels (up to `TROWELS`) are tools: there are as many as were packed (LOAD-01) and they are never used up. They wait at the tool rack (SIT-01).

### 5.2 Stations

| ID | Requirement | Pri | Check |
|---|---|---|---|
| PRD-01 | **Mixing** happens in a drum: that of the small mixer (PRD-17) or of a cement truck (VEH-03). Throwing or dropping an ingredient into the hopper adds it to the batch and removes the body. | MUST | H |
| PRD-02 | The sign over the mixer or truck shows the current batch against the recipe `1 cement : 2 sand : 2 gravel : 1 water`. | MUST | P |
| PRD-03 | Starting the drum (Use at the hopper or mouth, or Rotate at the wheel) mixes for `MIX_SECONDS`, faster while the truck drives, slower in the small mixer. | MUST | H |
| PRD-04 | Mix quality = 1 - 0.75 x error, clamped to [0, 1]. The error is the sum over the ingredients of the difference between their share of the batch and their share in the recipe. Below `MIX_MIN_QUALITY` the batch is slop: still usable, caps panel quality. | MUST | H |
| PRD-05 | A finished batch gives `BUCKETS_PER_BATCH` buckets per `RECIPE_ITEMS` ingredients, at least 1. It leaves through the chute of the truck, into a mold (VEH-04) or into an empty bucket (Use at the chute), or into buckets at the mouth of the small mixer. | MUST | H |
| PRD-17 | **Small mixer.** The concrete a bureau starts with: one waits on every site, free of charge, without being packed. A thing on wheels like the molds: rats push it, its wheels brake when let go, cranes lift it, the cargo truck hauls it. Its mouth takes up to `MIXER_CAPACITY` ingredients within `MIXER_RADIUS`, from paws or excavator, mixes at `MIXER_SPEED` and fills buckets only; pouring straight into a mold takes a truck. Tipped past `MOLD_SPILL` it loses what is in it; lost in the river it returns empty. The drum turns while it mixes and leans forward when the concrete is ready. | MUST | H (rules), P (looks) |
| PRD-06 | **Mold.** A thing on casters, not a station: rats push and turn it, its casters brake when let go, cranes lift it, the cargo truck hauls it. Its lever chooses the panel type while it is empty: wall, window, door, slab, stairs, stairwell (5.3). | MUST | H |
| PRD-07 | Drop a rebar bundle into an empty mold to reinforce it. Missing rebar costs `REBAR_PENALTY` quality. | MUST | H |
| PRD-08 | Pouring: drop a full concrete bucket into the mold, or hold it over the mold. The fill level rises visibly. The empty bucket comes back. | MUST | H |
| PRD-09 | **Tamping.** While the concrete is wet, rats jumping on it remove air bubbles: `TAMP_PER_JUMP` quality each, up to `TAMP_MAX`. Slop (below `MIX_MIN_QUALITY`) cannot be tamped. Panel quality = 0.8 x mix + tamping - rebar penalty. | MUST | H |
| PRD-10 | **Curing** takes `CURE_SECONDS` after the mold is full, wherever the mold is. The steam valve on the mold speeds it up while held. | MUST | H |
| PRD-11 | **Demold.** Using the lever of a cured mold ejects the panel as a heavy dynamic body and empties the mold. Walls stand up beside it; without room there (on a truck, or something in the way) they come out lying flat. Stairs always come out standing: beside it, or on top of it. | MUST | H |
| PRD-15 | Steam looks like steam: while the valve is open it blows out of nozzles around the mold and from a relief pipe on the boiler, rises, spreads, drifts and fades; it builds up and dies away with the hiss, the valve wheel and the pressure gauge. Curing concrete gives off thin wisps by itself. Steam close to the camera is thinner, so nobody works blind. | SHOULD | P |
| PRD-16 | The water tap is a standpipe with a brass tap over a basin. It drips, and runs for a moment when a bucket is filled. Its spout points into the yard, never at the fence. | SHOULD | H (direction), P |
| PRD-12 | Drop a panel or item that is stuck or wrong into the debris container to destroy it (a panel may also lean on it); tools go back to their place instead. Tools and molds lost in the river or off the world return too. Guarantees P3. | MUST | H |
| PRD-14 | **Wide mold (2x1).** Twice as long, casts the wide parts of ASM-10. Its lever goes round among those; it needs twice the buckets and one rebar bundle. | MUST | H |
| PRD-13 | A mold tipped past `MOLD_SPILL` loses its wet concrete. | SHOULD | H |

### 5.3 Panel types

Module size: width `PANEL_W`, height `PANEL_H`, thickness `PANEL_T`.

| Type | ID | Concrete (buckets) | Notes |
|---|---|---|---|
| Solid wall | `WALL` | 2 | |
| Window wall | `WINDOW` | 2 | hole for a window |
| Door wall | `DOOR` | 2 | rats can walk through |
| Floor / roof slab | `SLAB` | 2 | `SLAB_W` x `SLAB_W` x `SLAB_T`, lies flat, reaches the middle of the walls below |
| Stairs | `STAIRS` | 2 | 2.34 x 2.0 x 2.4 m, fills a room; ten steps of 0.22 m to the next floor, turning on a half landing (ASM-14) |
| Stairwell | `STAIRWELL` | 2 | a floor slab with a hole over the stairs (ASM-14) |
| Wide wall, double window, double door, wide slab | `...2` | 4 | two of the above and the corner between them in one piece, `WIDE_W` long, twice the mass (ASM-10) |

### 5.4 Assembly

| ID | Requirement | Pri | Check |
|---|---|---|---|
| ASM-01 | The building plan is a list of slots (type, position, yaw, storey). Unfilled slots show a translucent ghost. | MUST | H |
| ASM-02 | A panel of the right type, released within `SNAP_DIST` and `SNAP_ANGLE_DEG` of its slot, snaps in and becomes static. | MUST | H |
| ASM-03 | A slot is only open when the slots supporting it are filled (slab needs the walls below, a stairwell also the stairs under it; upper walls need the slab: in generated buildings the slabs they stand on, in the others the whole floor). | MUST | H |
| ASM-04 | **Cable and hook** of the cranes (VEH-02, VEH-13). Grab hooks or releases, Rotate steers the load by quarter turns. Loads swing. Everything but hand tools has lifting points: the middle one carries it level, the ones at the edges lift only that side. Rats can guide a hanging load by paw. | MUST | H |
| ASM-05 | A placed panel is **loose** until mortared: every joint of it needs mortar (ASM-12). | SHOULD | H |
| ASM-06 | Mortared panels hold unless ASM-07 breaks them. The contract completes when every slot is filled and mortared and every lamp burns (ELE-06); the free yard never does. | MUST | H |
| ASM-07 | **Crash damage.** Anything not held by paws, above all a load on the crane, that runs into a placed part knocks it out if the energy of the blow, 1/2 m v2 of the speed towards the part, reaches its strength: `BREAK_LOOSE`, `BREAK_LOADED` (loose, but another part rests on it) or `BREAK_MORTARED`. Speed from above counts only `BREAK_FROM_ABOVE`, so that setting a load down is safe. The part becomes an ordinary physical thing again, is pushed over in the direction of the blow, and its mortar is gone. | MUST | H |
| ASM-08 | **Collapse.** Parts that lose their footing come down too, mortared or not, storey by storey: a slab needs more than half of the walls it lies on, an upper wall needs a slab under it. A fallen part fits into a slot again once somebody has held or hoisted it. | MUST | H |
| ASM-10 | **Wide parts** replace two separate parts of the same type that stand or lie next to each other in a row. Both slots must be open and empty. The part fills both, holds once the joints of both have mortar (there is none where it goes on in the middle), and knocked out it leaves both. | MUST | H |
| ASM-14 | **Stairs inside.** A flight of stairs fills one room of a storey: up one side, round a half landing, up the other. The stairwell above it is a slab with a hole; the strip in front of the hole is where one storey's stairs end and the next one's begin. Both have a front and fit their slot only with it the right way round, so Rotate and the tag line of a crane go by it. Stairs stand on the stairwell below, need no walls, and find their slot from up to `STAIRS_DROP` above it: they slide down between walls that stand already. They have joints at the first step and at both ends of the half landing. Without its stairs a stairwell falls like without walls (ASM-08), because new ones could not get in under it. | MUST | H (rules), P (feel) |
| ASM-09 | Buildings of more than one storey without stairs of their own (ASM-14) have a scaffold with stairs at the east end, one landing per upper floor, so that rats reach every joint with a trowel. The walls in line with it have doors. In buildings several rooms deep it stands at one of the rows, and doors lead from there into every room. | MUST | H |

### 5.5 Mortar

By paw and trowel only, no vehicle is needed.

| ID | Requirement | Pri | Check |
|---|---|---|---|
| ASM-11 | **Mortar tub.** A thing to carry around, waiting beside the tool rack, one per site; scrapped or lost it returns. It arrives full. Once it holds `TUB_LOW` dollops or fewer, a new batch can go in: `TUB_CEMENT` cement, `TUB_SAND` sand and `TUB_WATER` water, dropped or poured in, no more than that. It is mixed by holding a trowel into it and going round and round: `STIR_METRES` of way through the tub give `TUB_DOLLOPS` dollops. | MUST | H |
| ASM-12 | **Flinging.** Use at the tub loads the trowel in the paws with up to `TROWEL_DOLLOPS`. Throw flings one of them; it flies in an arc, sticks where it lands and fills every joint within `MORTAR_SPLASH`, also those of the neighbours. Walls have joints at both ends and the foot (doors: no foot), slabs on every wall they lie on. Yellow marks show the open ones to whoever holds a trowel. An empty trowel is thrown as before. | MUST | H (rules), P (fun) |
| ASM-13 | Mortar in the face covers the eyes for `MUD_SECONDS`. It hurts nobody. | SHOULD | H (hit), P (looks) |

### 5.6 Electricity

By paw only, no vehicle is needed. Contracts say which ceilings want a lamp; on those sites a post with the main switch, a cable
drum and a crate of lamps stand west of the building.

| ID | Requirement | Pri | Check |
|---|---|---|---|
| ELE-01 | **Lamp places.** A contract can ask for lamps under some of its slabs, at least one on every storey, at most `MAX_LAMPS`. The switch post, drum and crate are only there if it does, on level ground and clear of everything else. | MUST | H |
| ELE-02 | **Hanging.** Use at the crate takes a lamp. Let go of, or thrown, within `LAMP_SNAP` of a free place under a placed slab, it clicks in. Whoever carries one sees the free places. | MUST | H (rules), P (looks) |
| ELE-03 | **Cables.** Use with empty paws at the drum or at a hanging lamp takes the end of a new cable; Use at another lamp plugs it in. A plug that comes to a lamp by itself (dropped) within `PLUG_SNAP` plugs in too. Lamps can be joined one after the other; everything joined to the mains in any way has power. Use at the drum winds a cable up again. At most `LOOSE_CABLES` loose ends at a time: taking one more winds up the oldest that nobody holds. | MUST | H |
| ELE-04 | **Laying.** A cable goes round corners: it bends where the plug was last in sight and straightens on the way back; behind the last pin (ELE-09) it pulls itself tight. It is `CABLE_LENGTH` long along its bends; at its end it holds the plug back and tears it from the paws of whoever goes on. A plug or lamp caught behind something is drawn in to the rat instead of slipping away. | MUST | H |
| ELE-05 | **Shocks.** Whoever holds the plug of a cable with power on it, also when a friend throws the switch meanwhile, is knocked down and drops it. Nobody dies of it. So switch off first: the switch does not answer to whoever holds a plug, but a friend may throw it. A live plug sparks and has a sign. | MUST | H (rules), P (looks) |
| ELE-06 | **Main switch.** Use toggles it. The contract completes only while every lamp burns. If a ceiling comes down its lamp falls too, the cables that ended there have loose ends again, and what hung on it goes dark. | MUST | H |
| ELE-07 | About half of the generated contracts want lamps, never those across the river, on whichever map: one per storey and up to 1 / 2 / 3 / 4 more (small / medium / large / gigantic), at most `MAX_LAMPS`. In houses with stairs inside they hang near the stairs, and on the way there from the front door, so that a cable laid through doors reaches. Each adds `PAY_LAMP` and `LAMP_SECONDS`, rounded up to minutes. Numbers from before there were lamps mean what they always did. | MUST | H |
| ELE-08 | Burning lamps light up the rooms around them (the three nearest to the camera). | SHOULD | P |
| ELE-09 | **Pins.** Throw with a plug in the paws fixes the cable to the wall, ceiling or ground under the crosshair, within `PIN_REACH`; a ghost shows where. A pin stays until Rotate takes the last one back, or its panel falls. Plugs are not thrown. Rotate with empty paws at a lamp pulls its cable out again. | MUST | H (rules), P (feel) |
| ELE-10 | **Canals.** A drill lies by the lamp crate wherever lamps are wanted. Holding Use with it at a built-in wall, ceiling or floor for `DRILL_SECONDS` drills a canal: not into the edge of an opening, nor where another part is behind it. Use at a canal with a plug in the paws leads the cable through; the plug sticks out on the other side until somebody takes it. Rotate, or Use at the canal it just came through, draws it back. | MUST | H (rules), P (feel) |

## 6. Contract mode

| ID | Requirement | Pri | Check |
|---|---|---|---|
| CON-01 | The contract is chosen and signed in the bureau (BUR-02 to BUR-04). Each has a plan, a deadline, a minimum average quality, a base pay. | MUST | H |
| CON-02 | A HUD order slip shows remaining panels per type, lamps, time left and current average quality. | MUST | P |
| CON-03 | Missing the deadline does not end the contract; pay drops by `LATE_PENALTY_PER_MIN` for every minute, or for every `LATE_SHARE` of the deadline if that is longer: a gigantic contract is not lost for ten minutes. | MUST | H |
| CON-04 | Inspection on completion: 0-3 onion stars from quality and time, pay in **bulbles**, a telegram from the Ministry. | MUST | H |
| CON-05 | The ledger, best stars per contract, bulbles and machines, belongs to a playthrough and is saved with it on the host (SAV-01). | SHOULD | H |
| CON-06 | A sandbox "free yard" with every mold and no deadline. | SHOULD | H |
| CON-07 | Categories. **1 small**: a bus stop or up to three rooms, one floor, 2 molds. **2 medium**: 1 to 2 floors, 9 to 47 panels, 3 molds. **3 large**: 3 to 5 floors, 34 to 135 panels, 4 molds. **4 gigantic**: 5 to 8 floors, up to 8 x 5 rooms and 1100 panels, 4 molds; nobody wrote one of these by hand. **Holiday**: the free yard. All contracts are open from the start. | MUST | H |
| CON-08 | `RETURN_SECONDS` after the inspection everybody is back in the bureau. The host can go back earlier from the pause menu, which gives the contract up. | MUST | H (return), P (menu) |
| CON-09 | **Generated contracts.** Each category but the holiday offers `OFFERS` contracts nobody wrote, from little to much work. Ground plans of up to 4 x 3 rooms, gigantic ones 8 x 5, with courtyards, terraces and towers, windows and doors, land, world (WLD-08), telegram, deadline, quality and pay all come from the contract's number. After every finished contract there are new ones; one that was given up stays. They have no best stars, the ledger counts them. | MUST | H (rules), P (fun) |
| CON-10 | **Pay follows the work:** `PAY_PANEL` for every panel, `PAY_STOREY` % more for each storey further up, then a few per cent for a hard land, a high quality and a short deadline. The deadline is `PLAN_SECONDS` plus `PANEL_SECONDS` per panel, 15 % less to 20 % more. A site that is away (WLD-10) adds `PAY_FAR` and `FAR_SECONDS`, one across the river `PAY_ACROSS` and `ACROSS_SECONDS`. | MUST | H |

### Generated contracts

`game/sim/orders.cpp`. A generated contract is a pure function of its number (category, place on the board, seed), which is all that is
on the wire and in saves. The ledger keeps one number for the whole board; a new playthrough starts with a random one.
**What a number stands for must never change**, or saved sites no longer fit their buildings: tests pin some of each kind.
Changes to names, sizes, dice or `worldgen.cpp` need a new range of numbers beside the old one.

| Bits of the number | Means |
|---|---|
| no bit above 28 | a contract by hand on its map drawn by hand (saves from before 0.16) |
| 29, not 30 | the same contract in a generated world: its index in bits 24-28, the world in 0-23. The board offers these |
| 30, bits 28-29 = 0 to 2 | generated, on a map drawn by hand (saves from before 0.16) |
| 30, bits 28-29 = 3, 26-27 = 0 to 2 | generated, in a world of its own: category in 26-27, place on the board in 24-25, seed in 0-23. The board offers small ones; the others are from before 0.19 |
| 30, bits 26-29 all 1, 24-25 = 0 to 2 | generated, with lamps (ELE-07), on a map drawn by hand: category in 24-25, place in 22-23, seed in 0-21 (saves from before 0.16) |
| 30, bits 24-29 all 1, 22-23 = 0 to 2 | generated, with lamps, in a world of its own: category in 22-23, place in 20-21, seed in 0-19. The board offers small ones; the others are from before 0.19 |
| 30, bits 22-29 all 1, 20-21 = 1 to 3 | generated, in a world of its own, medium to gigantic, stairs inside (ASM-14): category in 20-21, lamps in 19, place in 17-18, seed in 0-16. The board offers these |

| Category | Ground plans (rooms) | Storeys |
|---|---|---|
| small | 1, 2 or 3 in a row, some with an open front | 1 |
| medium | 2x1 to 4x2 | 1 to 2 |
| large | 2x2 to 4x3 | 3 to 5; at most 3 if 3 rooms deep, so that the ordinary crane reaches the middle |
| gigantic | 4x3 to 8x5 | 5 to 8 |

Since 0.19 generated houses of more than one storey and more than two rooms a floor have a stairwell (ASM-14) instead of the scaffold, those of 6 rooms
and more in a row two. It is a room without lamp or other doors than the one in front of the stairs; that room and the stairs stand on every storey, and nobody
has to walk through a stairwell to get anywhere. Longer houses than the large ones have a corridor on every floor along the row of the first stairwell. Gigantic
sites are always away from the yard (WLD-10), the building in the middle, so that a crane gets around it. The ordinary crane does not reach
the top of half of them (`arm_needed`): the computer and the paper say so. The long-boom crane does from 3 m away, the ultra heavy one from 6 m.

### Contract list

The ones written by hand. The number is the contract's place in `contracts()` (`game/sim/contracts.cpp`) plus one. Append only: it is on the wire and in the ledger.

| # | Name | Category | Land | Plan | Deadline | Min quality | Pay |
|---|---|---|---|---|---|---|---|
| 1 | Norm No. 1: The Bus Shelter of the People | small | meadow | 3 walls + 1 slab | 10 min | 0.30 | 800 |
| 2 | Housing Unit "Little Bulb" | small | meadow | 1 room: door, window, 2 walls, roof | 14 min | 0.40 | 1500 |
| 3 | Communal Stairwell Block A | medium | meadow | 2 rooms side by side, roof | 20 min | 0.50 | 2800 |
| 4 | Five-Year Plan in One Afternoon | medium | meadow | 2 storeys, 2 rooms each | 30 min | 0.55 | 6000 |
| 5 | Dacha for the Deputy Onion | small | meadow | 1 room on the plot across the river | 30 min | 0.45 | 5000 |
| 6 | Free Yard | holiday | meadow | plan of contract 4 with 4 lamps, never finished (CON-06) | none | 0.00 | 0 |
| 7 | Warming Hut No. 7 | small | tundra | 1 room | 14 min | 0.40 | 1800 |
| 8 | Bus Stop Where No Bus Goes | small | steppe | 2 bays: 5 walls, 2 slabs | 16 min | 0.40 | 2000 |
| 9 | Polar Station Onion-4 | medium | tundra | 3 rooms, 1 more on top | 32 min | 0.50 | 6500 |
| 10 | Canteen of the Cosmonaut Onions | medium | steppe | 3 rooms side by side, roof | 26 min | 0.50 | 4200 |
| 11 | Microdistrict Block K-4 | large | meadow | 4 storeys, 2 rooms each: 36 panels | 60 min | 0.50 | 16000 |
| 12 | House of a Thousand Onions | large | steppe | 5 storeys, 2 rooms each: 45 panels | 75 min | 0.55 | 22000 |
| 13 | Northern Colossus | large | tundra | 5 storeys, 3 rooms each: 65 panels | 100 min | 0.55 | 34000 |
| 14 | Onion Depot No. 3 | medium | meadow | 2 rooms, no windows: walls and doors in pairs, 2 slabs. Made for the wide mold | 18 min | 0.45 | 3400 |
| 15 | Reading Room for the Night Shift | small | meadow | 1 room, 1 lamp | 17 min | 0.40 | 1900 |
| 16 | Substation "Eternal Onion" | medium | steppe | 2 storeys, 2 rooms each, 4 lamps | 36 min | 0.50 | 7200 |
| 17 | Communal Stairwell Block B | medium | meadow | 2 storeys, a room and a stairwell each (ASM-14), no scaffold | 34 min | 0.50 | 6800 |

### Playthroughs

| ID | Requirement | Pri | Check |
|---|---|---|---|
| SAV-01 | A **playthrough** is one bureau with its ledger and the site it is working on. Saved with it: every thing, where it lies and whether it lies still, the building and its mortar, lamps, cables and the main switch, what is in molds, drum and buckets, vehicles, the load on the hook, time and deaths. Not saved: rats (they start at the spawn) and what they hold (it falls). | MUST | H |
| SAV-02 | Saves are text (`game/sim/save.cpp`) with a version. Damaged ones and those of a newer version are refused with a message, never loaded in part. | MUST | H |
| SAV-03 | They lie in `userData/Playtroughs/<name>.sav`, one file each; `userData/settings.cfg` is beside them (UI-02). `userData` is the folder of that name beside the game if there is one, otherwise in the user's data folder; `--user-data` names another. Ledgers and settings of older versions are taken over once, their files stay. | MUST | P |
| SAV-04 | The host saves by itself: on arriving in the bureau or on a site, when something is earned or bought, every `AUTOSAVE_SECONDS`, and on leaving. The pause screen saves on demand. Guests save nothing. | MUST | P |
| SAV-05 | The menu shows for each playthrough place, progress, stars, bulbles, machines, time played and date. Deleting asks again. | SHOULD | P |

## 7. The lands (levels)

Every contract is played in one of five lands, in a world made for it (WLD-08). Each has a levelled, fenced operating base (`Base` in `game/sim/lands.cpp`; on the parking lot if the site is away, WLD-10):
materials, tap, molds, vehicles, tools, debris container and the bureau's container from outside.

| Land | Looks | Base |
|---|---|---|
| Onion Meadows | green hills, river, bridge, quarry | the yard below |
| The Far North | snow, snowy pines, drifts, a frozen lake to drive on, crags | building in the west, supplies in the east |
| The Dry Steppe | sand, banded mesas, saxaul, feather grass | supplies in the north, building in the south |
| Onion City | level streets, towers, houses, shops, onion kiosks, lamps | any of the three above |
| The Great Onion Bog | hummocks, shallow pools, dead trees, reeds, peat stacks, log roads, mist | any of the three above |

### Generated worlds

`game/sim/worldgen.cpp`. The maps of the first three lands drawn by hand (seed 0) are described below; only old saves still use them.

| ID | Requirement | Pri | Check |
|---|---|---|---|
| WLD-08 | **A world of its own for every contract.** Relief, river, yard, building site, roads and plants are a pure function of the contract's number, so no two look alike, and host, guests and saves agree without sending any of it. | MUST | H (same number, same world; no two alike), P (looks) |
| WLD-09 | **The site can always be reached by vehicle.** Yard, site and quarry are thrown at random, then a path search joins them by a road: dry, no steeper than the vehicles like, wide, free of anything solid. A plan without such a road is thrown again. | MUST | H (every vehicle drives it in every land) |
| WLD-10 | **Near or away.** If the site is right beside the container, everything is in one yard of `YARD_HALF`, as before. If it is further away (`FAR_CHANCE` % of the worlds; in the meadow it may be across the river), everything but the building place is on a fenced parking lot of `LOT_HALF`: rats, container with tool rack, mortar tub and cigarette machine, vehicles in painted bays, cement, sand, gravel, water, rebar, small mixer, molds and debris container. The site has a yard of its own with nothing but the foundation, its scaffold and, if lamps are wanted, the switch post, drum and crate (ELE-01). What is needed there has to be driven there; the crane can do it without a cargo truck. A label shows the way to the site and, from there, back to the lot; computer and paper name the distance. | MUST | H (layout, crane brings a mold), P (does one find the way) |
| WLD-11 | **Onion City**: a grid of level streets, 40 m from one to the next, that ends at fences; between them towers, houses, shops, kiosks and parks, more of them on the horizon. | MUST | H (streets free, houses apart), P (looks) |
| WLD-12 | **The Great Onion Bog**: pools down to `BOG_FLOOR`, which a rat wades through and does not drown in. Yards and roads are dry. | MUST | H |

### The maps drawn by hand

The meadow: a levelled, fenced construction yard, `YARD_HALF` metres each way, origin at the centre, +Y up, in the middle of a
hilly landscape of `WORLD_HALF` metres each way.

- West: raw materials (cement pallet, sand, gravel, water tap, rebar rack)
- Centre: the molds start here
- East: foundation with ghost slots
- South: rat spawn, office container with the tool rack, debris container
- On both sides of the office container: all vehicles, facing the yard (WLD-07)
- Gates: east (road), west, south

| ID | Requirement | Pri | Check |
|---|---|---|---|
| WLD-01 | Hills, a crag and rising ground at the edge of the world, from one deterministic height function. Collision and drawing use the same mesh. | MUST | H |
| WLD-02 | Trees, rocks, bushes and grass; everything but bushes and grass is solid. | SHOULD | P |
| WLD-03 | A river deep enough to drown in, with a current, crossed by a bridge that carries the vehicles. The road leads over it to a quarry with sand and gravel heaps, and to a second building plot. | MUST | H |
| WLD-04 | A dirt road (`site_road`) from the bridge to the second building plot, levelled and free of trees, so that every vehicle gets there without driving over grass. | SHOULD | H |
| WLD-05 | Lands differ in height function, scenery, light, sky and base layout, and share the rules. Everything a contract needs stands on level ground inside a fence. Only the meadow has a river, only the bog has pools. | MUST | H (layout), P (looks) |
| SIT-02 | **Cigarette machine** under the window of the office container in every land, with two brands: *Rote Fackel* (red pack, a torch) and *Der Stahlmann* (steel blue pack, a man in a helmet). Use with empty paws in front of a drawer takes one, free of charge. The rat smokes it for `CIGARETTE_SECONDS` while it works; everybody sees it burn down to the filter and vanish. It goes out under water and is gone when the rat dies. | COULD | H (taking, burning down), P (looks) |
| SIT-03 | **Smoking too much.** Every cigarette lit counts; a rat gets over one in `SMOKE_FADE`. Whoever lights one that takes it above `SMOKE_LIMIT` (the third in a row, or the fourth when each is smoked to the end) is unwell for `SICK_SECONDS`: the picture blurs, doubles and sways, and the rat coughs, which everybody hears and sees. Texts stay sharp. It passes by itself and costs nothing else. | COULD | H (when), P (looks, sound) |
| SIT-01 | **Tool rack** on the yard side of the office container in every land: trowels hang on hooks, the buckets stand on a shelf below. Grab takes a trowel off; letting go of it within `HOOK_REACH` of a free hook hangs it up again. Trowels that are lost or scrapped return to a hook. | SHOULD | H |
| WLD-07 | In every land the vehicles start parked beside the office container, also on the parking lot (WLD-10), clear of the tool rack and the rats' spawn, and each can drive out on its own. There are `VEHICLES` places for any mix of them: the best of each kind has the place of its kind, the others take what is free. Where they are needed the rats have to take them. | MUST | H |
| WLD-06 | A construction site fence around the yard: wire panels in tube frames on rubber feet, an onion sign on each. You can see through it, but nothing gets through. | SHOULD | H |

## 7a. Vehicles

| ID | Requirement | Pri | Check |
|---|---|---|---|
| VEH-01 | Wheeled or tracked physics vehicles, one driver each. **Third-person** camera circling the vehicle with the mouse; it turns along with the vehicle and its boom or arm, and moves in when something static is behind it. The driver sits still and faces the way the seat does; only the head follows the view. Throw switches between driving and the tool. | MUST | H (driving), P (camera) |
| VEH-02 | **Mobile crane.** Each has a hook of its own, several can work side by side. Boom swings, luffs and extends; same cable and hooking as ASM-04; the chassis feels the load. It reaches over a fifth storey; a long boom swings slower (`BOOM_TIP_SPEED`), and the camera rises with the hook. The boom passes over the cab at its lowest. It is drawn as a working machine: sections that slide out of each other evenly (3, the long boom 4), a lift cylinder, rope from the winch over the head to the hook block, and outriggers that stand on the ground while the boom is in use (looks only: they carry nothing). | MUST | H (function), P (looks) |
| VEH-13 | **Ultra heavy crane.** Four axles, `TITAN_MASS`, and an arm out of whose outer section `TITAN_SECTIONS` more slide evenly, to `TITAN_BOOM_MAX`; even all the way out each still sits in the one before it. Its rope is long enough to reach the ground from there, it lifts `TITAN_CABLE_FORCE` and its winch is the fastest. Operated like the mobile crane. It is slow on the road but gets to every site, and stands firm with a wide slab at full reach. Two lift cylinders, four falls of rope, outriggers twice as wide (looks only). | MUST | H (function, sections, every road), P (looks, camera) |
| VEH-03 | **Cement truck.** The large mixer, `TRUCK_CAPACITY` ingredients; loaded through the hopper at the back by paw or excavator. | MUST | H |
| VEH-04 | Its chute swings and pours straight into a mold or bucket below. | MUST | H |
| VEH-05 | **Excavator.** Digs `DIG_SCOOPS` scoops from a sand or gravel heap and dumps them into a drum or on the ground. Its bucket shoves things. Hydraulic cylinders at boom, stick and bucket extend with the arm (looks only). | MUST | H |
| VEH-06 | A sunk or overturned vehicle returns to its parking spot; the driver can have it towed any time (Respawn). | MUST | H |
| VEH-07 | Digging into the terrain itself, felling trees. | LATER | - |
| VEH-08 | **Cargo truck.** Six wheels, long bonnet, stake bed wide enough for a mold or a slab. Whatever lies on the bed rides along by friction alone. | MUST | H |
| VEH-09 | Every vehicle has one or two orange beacons on its roof. The driver switches them on and off (L); they stay as they are when the driver gets out. Lit, they turn and sweep light over the surroundings. | SHOULD | H (switching), P (looks) |
| VEH-11 | Every vehicle has a horn (H), driving or working, each with its own pitch: the ultra heavy crane the deepest, the excavator the highest. Everybody hears it from where the vehicle stands. On foot the key does nothing. | SHOULD | H (sounding), P (pitch) |
| VEH-12 | A little grey smoke comes out of the exhaust pipe of every vehicle while its engine runs: a dark cough at the start, a thin thread when idling, more and darker under load. It thins out within two seconds and never hides the work. | SHOULD | P |
| VEH-10 | Every vehicle has its own engine sound: starter, idling, revs that rise through the gears and under load, dying away when the driver leaves. Tyres rumble, tracks clank, hydraulics whine, brakes hiss, reversing beeps. | SHOULD | P |

### Machines: owning, buying, packing

| ID | Requirement | Pri | Check |
|---|---|---|---|
| SHOP-01 | The bureau owns machines; they belong to the ledger. A new one has a mobile crane and the small mixer (PRD-17), the rest is bought. Playthroughs from before 0.18 keep their cement truck. | MUST | H |
| SHOP-02 | Of each vehicle there is an ordinary model and a heavy one in another colour that does its job better (`HEAVY_*`), but only one ultra heavy crane. | MUST | H (stats), P (looks) |
| SHOP-03 | **Motor pool:** lists every machine the bureau owns, how many of each, with what it can do. | MUST | H (list), P (readable) |
| SHOP-04 | **Motor shop:** lists every machine there is with its price. It never sells out: Use buys one more of the selected one as often as the bulbles suffice (up to `MAX_OWNED` of each). There is a shelf for cranes, cement trucks, excavators and cargo trucks: left/right goes to the next shelf, up/down along it. Shown are the price, how many are owned, bars that compare the machine with the best one on its shelf, and how many bulbles would be left or are missing. | MUST | H |
| SHOP-05 | **Miniature:** the motor pool, the motor shop and the machines of the packing list (LOAD-05) show the selected machine turning beside the list: the real model in its own paint, parked. | SHOULD | P |
| LOAD-01 | **Packing list.** Before signing, the rat at the computer chooses what comes along: machines (LOAD-05), and how many molds, wide molds, buckets and trowels. The last line signs; Use on a number goes there. Everybody sees it. | MUST | H |
| LOAD-02 | Molds and wide molds share the mold places of the contract; at most `WIDE_MOLDS` wide ones. | MUST | H |
| LOAD-03 | The small mixer, one ordinary mold, one bucket and one trowel always come along: without them nothing can be built. Machines are never needed. | MUST | H |
| LOAD-04 | Only what was packed is on the site. The list starts with the best machine owned of each kind and as many molds and tools as fit. | MUST | H |
| LOAD-05 | **Machines for the contract**, a page of the packing list: every machine the bureau owns and how many of it come along: any mix, as many as are owned, together at most `VEHICLES`. Left/right take one more or one fewer; Use takes one more and, when there cannot be more, none, so that a single machine is simply ticked. Throw goes back to the packing list. | MUST | H (rules), P (readable) |

Catalogue (`machines()` in `game/sim/rules.cpp`; append only, it is on the wire and in saves):

| Machine | Price | |
|---|---|---|
| mobile crane / long-boom crane | owned / 90000 | boom 16 / 21 m, faster hook |
| cement truck / jumbo cement truck | 30000 / 60000 | 24 / 36 ingredients, mixes faster |
| excavator / deep-scoop excavator | 18000 / 45000 | 4 / 8 scoops, faster |
| cargo truck / express cargo truck | 12000 / 36000 | faster |
| ultra heavy crane | 180000 | boom 34 m in five sections, lifts 1500 kg, slower on the road |

Prices are measured in work (CON-10). Done well, an ordinary medium contract brings about 11000 and an ordinary large one about 40000: no small
contract pays for a machine by itself, the cargo truck takes one or two medium ones, the excavator two, a heavy machine one to three large ones, the ultra heavy crane four to five. A gigantic one brings 65000 to 760000, for 3 to 30 hours of work.

## 7b. Death

| ID | Requirement | Pri | Check |
|---|---|---|---|
| DTH-01 | Things of `KILL_MASS` or more that hit a rat at `KILL_SPEED` crush it; lighter ones, down to `KILL_LIGHT_MASS`, need `KILL_LIGHT_SPEED`. Openings are real: a door panel can fall around you. | MUST | H |
| DTH-02 | A vehicle or the excavator bucket hitting a rat at `KILL_SPEED` kills it. Riding along does not. | MUST | H |
| DTH-03 | Landing faster than `FALL_KILL` kills. A shorter fall does nothing to a rat. | MUST | H |
| DTH-04 | Under water breath lasts `DROWN_SECONDS`. | MUST | H |
| DTH-05 | Falling into the hopper while the drum turns kills. | SHOULD | H |
| DTH-06 | A dead rat drops everything and is replaced at the spawn after `RESPAWN_SECONDS`, with an obituary. | MUST | H |
| DTH-07 | Every death costs `FUNERAL_COST` of the pay, at most `FUNERAL_MAX`. | MUST | H |

## 8. Art direction

| ID | Rule |
|---|---|
| ART-01 | Cartoon, low poly, flat vertex colours. No photo textures. |
| ART-02 | Two-band toon lighting plus a dark outline on objects. Steam and smoke (`Renderable::soft`) are the exception: smooth light, no edge. |
| ART-03 | Chunky proportions, hard shapes with a small chamfer that catches the light, exaggerated rat head, ears, teeth and hat. |
| ART-04 | Palette: concrete greys, warm khaki ground, red/mustard accents, pale blue sky. |
| ART-05 | Blender is the source of the models. New and reworked ones are made by hand in Blender and saved as `.blend` files under `art/`; `tools/export_models.py` writes their `.glb`. The vehicles are there already: `art/vehicles/`, one file each, and `wheel.blend` for the wheel and axle they share. Models without a `.blend` still come from `tools/make_assets.py` until they are reworked; a model has only one of the two sources. Without Blender at hand the committed `.glb` files are enough to build and play. Never edit a `.glb`. |
| ART-06 | Metres. Blender Z-up, exported Y-up. Origin at the base centre for props, at the volume centre for carried bodies. |
| ART-07 | Nothing floats: every part touches the rest of its model. `make_assets.py` and `export_models.py` check this and refuse to finish otherwise. Things on slopes reach into the ground. Shadows start where things stand. |
| ART-08 | Vehicles may be inspired by real ones but carry the onion, never real badges or insignia. |

## 9. Audio

Synthesised by `tools/make_sounds.py`, original only: grab, throw, drop/thud, splash, pour, ding (cured, mixed),
clunk (snap), squeak, click, jump, tamp, buzzer, fanfare, splat, dig, engine start, air horn, air brake, cough, slap (mortar), zap.
Loops: drum, steam, hydraulics, tyres, tracks, reversing alarm, and one engine per vehicle, played faster for higher revs; wind with birds.

| ID | Requirement | Pri | Check |
|---|---|---|---|
| UI-01 | A sound screen in the settings (UI-02) sets the volume in steps of 10 % for everything and separately for engines, machines, signals, rats and things, and surroundings. Every sound belongs to one category. Changes are heard at once and kept between runs. | SHOULD | P |
| UI-02 | Settings, reached from the menu and the pause screen, with a screen for each subject: game (name, help, folder), picture (full screen, vertical sync, anti-aliasing, shadows, outlines, width of view), sound, controls (mouse, keys), language; and a reset. They act at once, are written to `userData/settings.cfg` by themselves and read at the start. The file may be edited by hand; nonsense in it is ignored. | SHOULD | H (file), P (screens) |
| UI-05 | Keys and mouse buttons can be chosen. A key that is taken changes places with the old one. All prompts name the keys that are set. The arrows, Enter and Esc always work the menus. | SHOULD | H (rules), P (screen) |
| UI-06 | The menu: **Play**, settings, quit. Play offers: continue the newest playthrough, new one, load one, join a yard. | MUST | P |
| UI-03 | The interface speaks English (default), German, French, Russian and Romanian, chosen by each player for themselves. Every text exists in every language, plurals follow its rules. | SHOULD | H (complete), P (reads well) |
| UI-04 | The interface looks like the printed matter of the Ministry: paper and red ribbons with the ink outlines of the models, keys drawn as keys, progress as bars. Two fonts: Russo One for headlines, names and numbers, Roboto for reading. | SHOULD | P |

## 10. Controls

The usual keys; UI-05 lets players choose others.

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move | WASD | left stick |
| Help on/off | F1 | - |
| Camera | mouse | right stick |
| Jump; brake or hook / bucket up in a vehicle; pour from the chute | Space | A |
| Sprint | Shift | left stick press |
| Grab / release; hook, dig in a vehicle | left mouse | right trigger |
| Throw; fling mortar off a loaded trowel; pin a held cable | right mouse | left trigger |
| Use | E | X |
| Rotate held or hanging load; start the drum in the cement truck; take a cable pin back, pull a cable out of a lamp | R | right shoulder |
| Hook / bucket down | Ctrl or C | B |
| Vehicle beacons on/off | L | Y |
| Vehicle horn | H | left shoulder |
| Vehicle tool on/off | right mouse | left trigger |
| Respawn; tow the vehicle home | F5 | back |
| Menu | Esc | start |
| At the computer: choose / category, shelf, amount | W, S / A, D or arrows | left stick |
| At the computer: open, take the paper, buy, tick, sign / back, stand up | E or left mouse / right mouse | X / left trigger |

## 11. Multiplayer

| ID | Requirement | Pri | Check |
|---|---|---|---|
| NET-01 | Listen server: the host simulates all physics and game rules. Clients send input, never state. | MUST | H |
| NET-02 | UDP, default port `NET_PORT`. Join by IPv4 address or host name, with `:port` if it is not the usual one. No third-party service. | MUST | H |
| NET-03 | 2-4 players. A fifth is refused with a reason. A version mismatch is refused. | MUST | H |
| NET-04 | Host sends snapshots at `SNAPSHOT_HZ`: level, rats, bodies, stations, slots, contract, desk. Lost packets are harmless: a snapshot is complete for what it lists, except for a building the client has already (NET-12). | MUST | H |
| NET-05 | Clients interpolate remote state. The local rat responds immediately (client-side prediction, smoothed correction). | SHOULD | H |
| NET-06 | A disconnect drops whatever that rat held; the game carries on. Timeout `NET_TIMEOUT`. | MUST | H |
| NET-07 | Hole punching, IPv6, internet lobby browser, host migration. | LATER | - |
| NET-08 | The menu lists up to 3 yards found by broadcast on the same network. | SHOULD | H |
| NET-09 | A client that hears nothing for `NET_TIMEOUT` keeps knocking for `NET_REJOIN` and gets back in by itself. | SHOULD | H |
| NET-10 | Snapshots larger than `NET_DATAGRAM` are sent in parts, because VPNs and some routers drop fragmented packets. | MUST | H |
| NET-11 | The host asks the home router (UPnP) to forward the port while the yard is open, and closes it again. The pause screen shows the addresses to send to friends, copies them, and says what to do when the router will not help. `--no-upnp` turns it off. | SHOULD | H (router dialogue), P (real routers) |
| NET-12 | **Large buildings.** A panel in its slot is described by the slot. The whole building has a revision (a number made from its contents); clients name the one they have with every input, and the host leaves the building out of the snapshot while it is still the same. Works for `MAX_SLOTS` panels. | MUST | H |

Internet play needs a router that opens the port (NET-11), a port forwarded by hand, or a virtual LAN. Behind a provider
that shares one IPv4 address among customers (carrier NAT, DS-Lite) only the virtual LAN works.

## 12. Architecture

```
engine/            forked SpaghettiEngine: window, GPU rendering, physics (Jolt), input, assets, audio, sockets, router ports
game/sim/          the whole game as a simulation: no window, no GPU, no SDL video. Testable headlessly.
game/net/          wire format, host and client
game/client/       rendering of sim state, camera, HUD, menus, audio cues
tests/             headless tests of engine and sim
art/               .blend files, the source of the models made by hand
tools/             asset and sound generators, model export, setup and build scripts
assets/            exported and generated .glb, generated .wav, font
```

Invariants (do not break):

- **INV-1** `game/sim` never includes renderer, window or audio headers. It emits events; the client turns them into sound.
- **INV-2** The host's sim is the only authority. Client code never changes rules state.
- **INV-3** The sim runs at a fixed 60 Hz. No wall-clock time inside it.
- **INV-4** Everything on the wire is written and read through `net/wire.hpp`, with bounds checks on read.
- **INV-5** Jolt stays private to the engine.

### Hitboxes

| ID | Requirement | Pri | Check |
|---|---|---|---|
| PHY-01 | Static and kinematic things collide with the exact mesh of their model (`model_mesh`): stations, buildings, fence, trees, rocks, bridge, seated panels, the excavator's bucket. | MUST | H |
| PHY-02 | Things that move freely (carried things, loose panels, molds, vehicles) use boxes, because Jolt meshes have no volume. `prop_shape` and `vehicle_shape` must match the models. | MUST | H |
| PHY-03 | The client's prediction uses the same shape for a thing as the host does. | MUST | H |

## 13. Tuning constants

| Name | Value | Unit |
|---|---|---|
| PANEL_W / PANEL_H / PANEL_T | 2.4 / 2.0 / 0.24 | m |
| SLAB_T | 0.2 | m |
| SLAB_W | PANEL_W + PANEL_T = 2.64 | m |
| PANEL_PITCH / WIDE_W | 2.64 / 5.04 | m |
| PANEL_MASS / MOLD_MASS (wide ones: twice) | 120 / 160 | kg |
| MOLD_ROLLING / MOLD_BRAKED | 0.05 / 1.0 | friction |
| MOLD_SPILL | 0.7 | y of its up axis |
| RAT_CARRY_FORCE | 700 | N |
| RAT_WRIST / RAT_WRIST_PANEL | 30 / 150 | Nm |
| RAT_RADIUS / RAT_HEIGHT / RAT_FEET | 0.28 / 1.0 / 0.45 | m |
| RAT_EYE | 0.35 | m above the character position |
| RAT_WALK / RAT_SPRINT | 3.8 / 6.0 | m/s |
| RAT_JUMP | 5.0 | m/s |
| GRAB_REACH / GRIP_BREAK | 1.9 / 1.8 | m |
| HOLD_NEAR / HOLD_FAR / HOLD_LIGHT | 0.7 / 1.4 / 1.15 | m |
| HOOK_REACH | 0.6 | m |
| REACH | 2.2 | m |
| THROW_SPEED | 8 | m/s |
| KNOCK_SPEED / KNOCK_TIME | 5.5 / 1.5 | m/s / s |
| KILL_MASS / KILL_SPEED | 40 / 2.2 | kg / m/s |
| KILL_LIGHT_MASS / KILL_LIGHT_SPEED | 8 / 10.5 | kg / m/s |
| FALL_KILL | 10.5 | m/s |
| DROWN_SECONDS / RESPAWN_SECONDS | 4 / 6 | s |
| FUNERAL_COST / FUNERAL_MAX | 0.05 / 0.5 | of pay |
| MIX_SECONDS | 8 | s |
| MIX_MIN_QUALITY | 0.5 | - |
| RECIPE_ITEMS | 6 | - |
| BUCKETS_PER_BATCH | 4 | - |
| BUCKETS_PER_PANEL | 2 | - |
| MIXER_CAPACITY / MIXER_SPEED | 12 / 0.7 | ingredients / x speed |
| MIXER_MASS / MIXER_RADIUS | 90 / 0.6 | kg / m |
| AUTOSAVE_SECONDS | 60 | s |
| BUCKETS / TROWELS / WIDE_MOLDS | 4 / 2 / 1 | at most on a site |
| ITEMS_PER_KIND / MAX_PANELS (not in a slot) | 12 / 20 | - |
| REBAR_PENALTY | 0.25 | - |
| TAMP_PER_JUMP / TAMP_MAX | 0.05 / 0.2 | quality |
| CIGARETTE_SECONDS | 60 | s |
| SMOKE_LIMIT / SMOKE_FADE | 2.5 / 240 | cigarettes / s for one |
| SICK_SECONDS / COUGH_EVERY | 8 / 1.9 | s |
| CURE_SECONDS / STEAM_MULTIPLIER | 25 / 2.5 | s / x |
| TUB_CEMENT / TUB_SAND / TUB_WATER | 1 / 2 / 1 | for one tub |
| TUB_DOLLOPS / TUB_LOW / TROWEL_DOLLOPS | 32 / 8 / 4 | dollops |
| STIR_METRES | 7 | m |
| FLING_SPEED / FLING_LIFT / FLING_SECONDS | 10 / 1 / 0.2 | m/s / m/s upwards / s |
| MORTAR_SPLASH / MUD_SECONDS | 0.6 / 5 | m / s |
| SPLATS / BLOBS | 24 / 16 | at most |
| MAX_LAMPS / LAMP_DROP | 10 / 0.2 | per contract / m below the ceiling |
| LAMP_SNAP / PLUG_SNAP | 0.6 / 0.5 | m |
| CABLE_LENGTH / CABLE_PULL | 40 / 1200 | m / N |
| CABLE_BENDS / LOOSE_CABLES / MAX_CABLES / MAX_CANALS | 32 / 4 / 16 / 32 | at most |
| PIN_REACH / PIN_LIFT / DRILL_REACH | 2.6 / 0.04 / 2.2 | m |
| DRILL_SECONDS | 1.5 | s |
| PAY_LAMP / LAMP_SECONDS | 200 / 75 | bulbles / s, per lamp |
| SNAP_DIST / SNAP_ANGLE_DEG | 0.6 / 20 | m / deg |
| STAIRS_DROP | 2.1 | m |
| BREAK_LOOSE / BREAK_LOADED / BREAK_MORTARED | 110 / 350 / 600 | J |
| BREAK_FROM_ABOVE | 0.35 | of the speed |
| BREAK_MIN_SPEED | 0.8 | m/s |
| SIGN_SECONDS / RETURN_SECONDS | 2 / 25 | s |
| MOLDS / MAX_CONTRACTS (by hand) | 4 / 32 | - |
| OFFERS | 4 | per category |
| PAY_PANEL / PAY_STOREY / PAY_ACROSS | 300 / 25 / 2000 | bulbles / % / bulbles |
| PLAN_SECONDS / PANEL_SECONDS / ACROSS_SECONDS | 420 / 84 / 900 | s |
| LATE_PENALTY_PER_MIN / LATE_SHARE | 0.1 / 0.01 | of base pay / of the deadline |
| CRANE_LIFT_SPEED | 1.8 | m/s |
| CRANE_GRAB_RADIUS | 1.4 | m |
| ROPE_MIN / ROPE_MAX / CABLE_FORCE | 0.6 / 18 / 6000 | m / m / N |
| DRIVE_SPEED / DIGGER_SPEED | 9 / 3.5 | m/s |
| BOOM_MIN / BOOM_MAX / BOOM_LOW / BOOM_HIGH | 4.5 / 16 / 0.12 / 1.25 | m / rad |
| BOOM_SLEW / BOOM_LUFF / BOOM_TELESCOPE | 0.55 / 0.35 / 1.2 | rad/s / rad/s / m/s |
| BOOM_SLEW_ACCEL | 0.6 | rad/s2 |
| BOOM_TIP_SPEED | 5 | m/s |
| DIG_REACH_MIN / MAX / DIG_LOW / HIGH | 2.1 / 4.0 / -0.3 / 3.2 | m |
| DIG_SPEED / DIG_SWING / DIG_SCOOPS | 1.6 / 0.9 / 4 | m/s / rad/s / - |
| TRUCK_CAPACITY / POUR_SECONDS / HOPPER_RADIUS | 24 / 1.2 / 1.1 | items / s / m |
| TITAN_SECTIONS / TITAN_BOOM_MIN / TITAN_BOOM_MAX | 5 / 6.8 / 34 | - / m / m |
| TITAN_TELESCOPE / TITAN_LIFT_SPEED | 2.4 / 3.6 | m/s |
| TITAN_ROPE_MAX / TITAN_CABLE_FORCE | 38 / 15000 | m / N |
| TITAN_SPEED / TITAN_MASS | 7 / 14000 | m/s / kg |
| HEAVY_BOOM_MAX / HEAVY_LIFT_SPEED | 21 / 2.8 | m / m/s |
| HEAVY_CAPACITY / HEAVY_SCOOPS | 36 / 8 | items |
| HEAVY_MIX / HEAVY_DRIVE | 1.6 / 1.35 | x speed |
| MAX_OWNED | 999 | of each machine |
| VEHICLE_LOST_SECONDS | 5 | s |
| NET_PORT | 27015 | UDP |
| MAX_SLOTS | 1200 | panels of a building |
| SNAPSHOT_HZ | 30 | Hz |
| NET_TIMEOUT / NET_REJOIN | 5 / 20 | s |
| NET_DATAGRAM | 1200 | bytes |
| MAX_PLAYERS / VEHICLES | 4 / 6 | - / places on a site |
| YARD_HALF / OUTPOST_HALF / WORLD_HALF | 24 / 22.5 / 100 | m |
| LOT_HALF | 16 | m |
| FAR_CHANCE | 55 | % of the worlds |
| PAY_FAR / FAR_SECONDS | 800 / 240 | bulbles / s |
| BOG_FLOOR | -1.2 | m |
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

Voice chat, matchmaking, destructible concrete fracture, interior furnishing,
plumbing, electricity beyond lamps and their cables, console ports.

## 16. Status (2026-12-30)

Implemented: every MUST and SHOULD requirement above. NET-07 and VEH-07 (LATER) are not.
**H** checks live in `tests/sim_test.cpp`, `tests/net_test.cpp`, `tests/settings_test.cpp`, `tests/lang_test.cpp` and `tests/animation_test.cpp`. No **P** check has been done by a human.

## 17. Open questions for playtesting (P)

- Is the way to a site that is away part of the fun or a chore? Is `FAR_CHANCE` right, and do `FAR_SECONDS` make up for it?
- Does one find the site by label and road? Is it clear that everything has to be brought from the parking lot, and is it better to cast there or at the site?
- Is wading through the bog a shortcut worth taking? Is the city too tight for the crane?
- Are the BREAK_ strengths right? 120 kg break a mortared wall at about 3.2 m/s, a loose one at 1.4, a loose one under a roof at 2.4.
- Are 36 to 65 panels in an hour or so realistic for 2 to 4 rats, or do large ones need longer deadlines or bigger batches? Are generated ones of 130 panels in three hours still fun?
- Gigantic houses of up to 1100 panels take many evenings (the playthrough is saved): do four molds and 20 loose panels keep a crew busy, or do they need more of both?
- Do rats find their way up the stairs and out of a stairwell in a house of 40 rooms a floor? Are two steps' worth of room in front of the stairs enough?
- Is the computer readable on small windows, and is choosing with W/S/A/D obvious?
- Is `RAT_CARRY_FORCE` right? One rat can drag a panel by one side, slowly.
- Are the prices of machines right, and is the packing list a choice or a chore?
- Is the wide mold worth its 240 kg parts?
- Is curing long enough to force parallel work, short enough not to bore?
- Do KILL_SPEED and the funeral cost make death funny or annoying?
- Can two rats steer a panel into its slot by paw, or does it need more help lining up?
- Is building with only the mobile crane fun, and is the crane camera good enough to aim the hook?
- Do loads stay on the cargo truck without straps, or should there be some?
- Does the camera of the ultra heavy crane show enough at 34 m, and is it worth its price?
- Are six places for vehicles enough, and are two cranes on one site fun or chaos?
- Is the small mixer enough to start with, and is a cement truck worth its price after it?
- Is the excavator worth driving compared to carrying sand by paw?
- Is the crane fun for the operator, or should it move faster?
- Is flinging mortar easy enough to aim, and does stirring the tub stay funny the third time?
- Is dragging cables through a building fun or fiddly, are 40 m right, and do shocks make four rats laugh?
- Is tamping by jumping readable without a tutorial?
