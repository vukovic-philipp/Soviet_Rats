# Soviet Rats

A physics co-op game for 2 to 4 rats in hard hats who build prefabricated apartment blocks for the
**Soviet Onion**, an invented state with a great many onions and very little patience.

You see the yard through a rat's eyes, and your vehicle from outside. Mix concrete, reinforce the mold, pour, stamp out the bubbles, steam it, crane the panel into place, fling mortar into the joints, hang the lamps and throw the main switch.

![The build site](docs/screenshot.png)

## Build (Windows 10/11)

Needs git, Python 3 and a graphics driver with Vulkan. Everything else is downloaded into `.deps\`
(about 400 MB of downloads, no admin rights):

    powershell -ExecutionPolicy Bypass -File tools\setup_windows.ps1
    powershell -ExecutionPolicy Bypass -File tools\build.ps1
    build\bin\SovietRats.exe

To hand the game to friends, make a self-contained folder and zip it:

    powershell -ExecutionPolicy Bypass -File tools\package.ps1

## Build (Linux)

With Nix, `nix develop` provides everything (CMake, Ninja, glslang, SDL3, glm). Otherwise install those
yourself, plus a Vulkan driver.

    nix develop
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build
    ctest --test-dir build --output-on-failure -j 4
    build/bin/SovietRats

## Play together

One player picks **Play** and starts or continues a playthrough; the others pick **Play**, **Join a yard**. Everybody needs the same version of the game, and the host must allow it
in the Windows firewall when asked.

- **Same network:** the yard shows up in the others' list under **Join a yard**. Pick it.
- **Over the internet:** the game asks the host's router to open the port (UPnP) for as long as the yard is open. The host
  presses **Esc**, picks **Copy internet address** and sends it to the friends, who paste it under **Join a yard at** with Ctrl+V.
- **If the router will not:** the Esc screen says why. Allow UPnP for this computer in the router's settings, forward
  **UDP port 27015** by hand, or have everyone join the same virtual LAN. If the provider shares one internet address among
  customers (common with cable and fibre), only the virtual LAN works.

Whoever loses the connection is let back in automatically if it returns within about 25 seconds.
`--no-upnp` leaves the router alone.

## Contracts

You start in the bureau, a locked container with a desk and an old computer. Press **E** at the computer. It has three pages:

- **Contracts:** choose with **W/S** and **A/D**, press **E** to take out the paper, and once more for the packing list.
  Its first line opens your machines: choose with **A/D** how many of each come along, up to six together. Below it you set the number of molds and tools.
  The last line signs, and everybody is on the site.
- **Motor pool:** the machines you own. You start with a crane. A small mixer is on every site.
- **Motor shop:** cranes, cement trucks, excavators, cargo trucks and heavier models, up to the ultra heavy crane whose arm slides out
  in five sections to 34 metres. It never sells out: buy as many as you can pay for.

- **Small:** a bus stop or a single room.
- **Medium:** one or two floors.
- **Large:** three to five floors, 34 to 135 panels. Bring friends.
- **Gigantic:** five to eight floors, up to 8 x 5 rooms on each. Hundreds of panels, many evenings, and a crane with a long arm.

Houses with several floors have their stairs inside. Cast a flight of stairs and put it in first, then the walls around it, then the stairwell slab on top.

Contracts take you to the Onion Meadows, the Far North or the Dry Steppe, each with a small base to work from.
Sometimes the building site is somewhere else: then the container, materials and molds are on the parking lot where you start, and
you have to drive what you need to the site. After the inspection you are taken back to the bureau.

## Playthroughs

The host's game saves itself: the bureau with its stars, bulbles and machines, and the site just as you left it. **Play** in the menu
continues, starts, loads or deletes playthroughs. They lie in the folder `userData/Playtroughs`, next to `userData/settings.cfg`
(**Settings, Game** opens the folder). Put a folder called `userData` beside the game to keep everything there, on a stick for example.

## How to build a wall

1. Take cement, sand and gravel from the piles and drop them into the mouth of the **small mixer**, or into the hopper at the
   back of a **cement truck** if you own one: **1 : 2 : 2**, plus **1** bucket of water from the tap. Lift things before you walk up to it. The excavator can
   shovel sand and gravel in, four at a time.
2. Press **E** there to start the drum.
3. Press **E** with an empty bucket at the mixer to fill it. A truck also pours straight from its chute into a mold.
   The small mixer has wheels: grab it to push it to your molds, and do not knock it over.
4. At a mold, pick the panel type with its lever: walls, windows, doors, slabs, stairs and the stairwell slab above them. Drop in rebar, then two buckets of concrete.
5. Jump on the wet concrete. Hold **E** at the steam valve to cure faster.
   Molds have casters: grab one to push it, or put it on a truck and cast where you build.
   The **wide mold** (2x1) takes four buckets and casts two neighbouring panels in one piece.
6. Pull the mold lever to demold. Drag the panel together, or lift it with the mobile crane, into a blue ghost.
   Stairs and stairwells only fit the right way round: turn them with **R**. Let go of the stairs above the walls and they slide down between them.
7. Take a trowel from the rack on the blue container (the buckets are there too), press **E** at the mortar tub beside it and fling
   the mortar at the yellow marks with the **right mouse button**: a panel holds once all its joints are full. When the tub runs low, throw in
   1 cement, 2 sand and a bucket of water and swirl the trowel around in it. Mortar also sticks to faces.
8. Some buildings want light. Take a lamp from the crate and let go of it under the ceiling. Press **E** at the drum for a cable and
   **right click** to pin it to the wall you look at (**R** takes the last pin back). For a short cut take the drill by the crate,
   hold **E** at a wall or ceiling, and lead the cable through the hole with **E**. Press **E** at the lamp to plug it in; cables also
   run from lamp to lamp. Then throw the main switch. Never hold a plug while the power is on.

## Weight

Things hang from the point where you grab them. Take a bar at one end and the other end drags; take it in the
middle and it balances. A panel is too heavy for one rat: alone you can only pull one side of it. Crane loads
swing on a real cable, and a slab hooked at one edge lifts only there.

A load that crashes into the building knocks parts out of it. Mortared ones take a much harder blow, but not any blow, and
whatever rested on a missing part comes down as well.

## Ways to die

Falling or tipping panels, vehicles, falls from more than about five and a half metres, the river (rats cannot
swim) and the hopper of the running cement truck. The state sends a replacement after a few seconds and deducts the funeral.

## Vehicles

You see them from outside; the mouse turns the camera. **E** gets in and out, **right mouse** switches between driving and
the machine's tool, **L** switches the beacon lights, **F5** has it towed home.

| | Tool |
|---|---|
| Cranes | A/D swing, W/S lower and raise the boom, Shift+W/S extend, Space/Ctrl hook, left mouse hooks and releases |
| Cement truck | throw ingredients (or an excavator load) in at the back, **R** starts the drum, A/D swing the chute, hold Space to pour |
| Cargo truck | hauls molds, panels and rats on its bed; left mouse is the horn |
| Excavator | A/D swing, W/S reach, Space/Ctrl up and down, left mouse digs in a heap and dumps |

## Controls

| | |
|---|---|
| WASD, mouse | move, look |
| Space, Shift | jump, sprint |
| Left / right mouse | grab what is under the crosshair or put it down / throw |
| E | use |
| R | turn what you carry |
| Space / Ctrl (crane) | hook up / down |
| L (at the wheel) | beacon lights on / off |
| F1, F5, Esc | help, respawn, menu |

A gamepad works too.

**Settings** in the menu and on the Esc screen are remembered in `userData/settings.cfg`:

- **Game:** your name, help at the start
- **Picture:** full screen, vertical sync, anti-aliasing, shadows, outlines, width of view
- **Sound:** separate volumes for engines, machines, signals, rats and things, and the surroundings
- **Controls:** mouse speed, inverted view, and every key
- **Language:** English, German, French, Russian, Romanian. Everybody in a yard can use their own.

## Status

First playable. The rules and the networking are covered by automated tests; handling and balance are only as
good as the last playtest.

## Documents

- [Game design document](docs/GDD.md)
- [Guide for AI agents and contributors](AGENTS.md)

## Credits

Engine: a fork of [SpaghettiEngine](https://github.com/vukovic-philipp/SpaghettiEngine) by vukovic-philipp,
built on SDL3, Jolt Physics, glm, cgltf and stb. Fonts: Roboto, and Russo One by Jovanny Lemonad
(SIL Open Font License, `assets/RussoOne-OFL.txt`). Models and sounds are generated by the
scripts in `tools/`.
