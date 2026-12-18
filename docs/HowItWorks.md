# How it works

What Astro-YLib does inside the game, and why. You don't need this to make a planet mod. It helps when
something breaks, after a game update, or if you want to extend the core.

## 0. Core and planet mods

```
ue4ss/Mods/AstroYLib/dlls/main.dll        the core: a UE4SS C++ mod, the only part with game addresses
ue4ss/Mods/<Mod>/ylib/<Mod>.dll           planet mods: plain DLLs (no UE4SS), loaded by the core
```

1. UE4SS starts the core. In `on_unreal_init` the core scans `Mods/*/ylib/*.dll` (folders sorted by name),
   skipping mods with a `disabled.txt` or `<Mod> : 0` in `mods.txt`. UE4SS itself ignores those folders, since
   they have no `dlls/` or `scripts/`.
2. For each DLL it calls the exported `YLib_Register(const YLibApi*)`. The mod's setup function describes its
   planets with the C++ structs, and `PlanetMod.hpp` hands them over as the C structs of `YLibApi.h`.
3. The core copies everything into its own structs (`Api.cpp`), turns catalog names into game paths
   (`Catalog.cpp`), checks that biome names are unique across mods, then builds its tables and installs the hook.
4. The terrain functions stay in the planet mod's DLL; the core's generators call them through plain function
   pointers. That is why the core never unloads a planet mod.

Why this split: game updates move addresses and assets. With everything game-specific in the core, a fixed core
release repairs every planet mod at once, and planet mods need no RE-UE4SS build to compile.

**Compatibility rules for the interface** (`include/YLib/YLibApi.h`): every struct starts with `Size`; fields and
`YLibApi` functions are only appended; the core reads only what `Size` covers and uses defaults for the rest;
`YLIB_API_VERSION` changes only when something must break, and then the mod refuses to register with a clear log line.

All addresses are for `Astro-Win64-Shipping.exe` with TimeDateStamp `0x6AF45078` (UE 4.27, image base
`0x140000000`). They are collected in [`src/Layout.hpp`](../src/Layout.hpp), inside the core.
Before the core calls any native function, it compares that function's first bytes with what it expects. On a different build it logs
an error and skips the step.

## 1. The hook

Terrain2 (Astroneer's voxel planet system) starts chunk generation only from
`UVoxelVolumeComponent::TickComponent`. So the first tick of a planet's voxel component is the last safe
moment to change its biomes. The library replaces slot 106 of that class's vtable (`0x1459020B8`, original
`0x1441EB3B0`) and calls the original afterwards.

If the slot already points outside the game exe, another mod has hooked it. The core then chains after that mod
instead of refusing. If no planet mod registered anything, the core does not install the hook at all.

On every tick it checks, in this order:
1. **one of our planets**: on the first tick it builds the planet (§3); after that it keeps the sky in step twice a second;
2. **a stock planet, first tick in this world**: it applies `Stock::AddPlacement` changes, and if the planet is a
   template, it spawns our planets (§2). Actors flagged `RF_Transient` are skipped: those are planets spawned at runtime.

A new `UWorld` (loading a save, returning to the menu) resets the per-world state.

## 2. Spawning a planet

Planets are `AAstroPlanet` actors placed in the level (`Staging_T2`); the game never creates one in code. The
library does what the level would have done:

1. `BeginDeferredActorSpawnFromClass(T2_Planet_Terran_C)` at a **slot** near the level origin (see below).
2. Before `FinishSpawningActor`, it sets these fields: `OrbitingBody` = the sun, `Seed`, `Name`, `WorldSize`,
   `IsStartingPlanet = false`, no gateway chambers or core engine (`GatewayObjectPlacementProperties`), the
   atmosphere fields, and the cloud and aurora actors. It also flags the actor `RF_Transient`, so it is never saved
   and is spawned again on each load.
3. **Size**: while `FinishSpawningActor` runs, the blueprint's voxel-component archetype
   (`TerranVoxels_GEN_VARIABLE`) gets our `BaseVolumeRadius` / `TopsoilDepth`. The old values are put back right
   after. Registration computes every layer radius from these values (`0x1441E07D0`), and the fog sphere is sized from them too.
4. **Fog**: `BeginPlay` skips the fog setup (`0x141B8C2C0`) for a planet spawned at runtime, so the library calls it itself.
5. **Orbit**: the actor never moves. Only its `ProxyComponent` (the far-away image) travels along the orbit.
   The library moves the proxy onto the orbit through the planet's virtual functions (`+0x650` set, `+0x658` get),
   then calls `ASolarBody::SetOrbitingBody` (`0x141B8F5C0`), which turns the proxy's position into the orbit.
6. **Registration**: the planet is added to `USolarSystem.Planets` / `SolarBodies` (normally filled once per
   world by `0x141B7A6A0`) and to the gateway system: `AGatesGameMode+0x658`, a native
   `TMap<TWeakObjectPtr<AAstroPlanet>, FPlanetGateObjects>`, and `GameState.ReplicationData`. The gate handler
   `0x1419DD280` does not check for missing planets. Without this, sending the rocket there crashed the game.

**Why slots:** the player walks on the actor, not on the orbit image. Far from the origin, floats get too
coarse for the character's ground check, and the character jitters. Stock planets stand at X = −3M … 3M (Y = Z = 0), and the solar
control room at (−816040, −816040, 0). The slots keep 1M away from those and stay below 1 048 576 from the
origin (float step ≤ 0.0625). Slot 0 is (500000, 870000, 0).

## 3. Building a planet (first tick of its voxel component)

| step | what | where |
|---|---|---|
| palette | appends the planet's colours to `MaterialPalette.PaletteEntries` (copies of `Plains 2`), then rebuilds the runtime palette with `0x1441F2AD0` (one MaterialInstanceDynamic per entry). The palette is an asset shared with Sylva, so entries are found by name (`<biome>/<colour>`) and only added once | `Builder.cpp` |
| biomes | per biome: a deep copy of the template's `Plains` `FSurfaceBiome`, with a new `UProceduralModifier` whose function slots point to our code: `+0x88` Entry, `+0x90` BiomeWeight, `+0x98` Height. Every layer loses its stock placements and tunnels and gets our placement modifier. Then only our biomes stay. Weight cutoffs are set to 0 / 1, and all biomes get the same priority | `Builder.cpp` |
| caves | every crust / mantle / core layer gets our cave modifier. The arrays are only edited in place: the component keeps pointers to them (`+0x19C58`). The top layer is stretched up to overlap the topsoil, so the entrances are not blocked by a thin plug | `Builder.cpp` |
| global | `GlobalBiome` actors are removed, except `KeepGlobalActors` (landing pads), and their biome restriction is lifted | `Builder.cpp` |
| region names | `PlanetDisplayNameDatabase.PlanetToBiomeNameMap[planet].BiomeToDisplayNames[biome] = text`, written directly into the UE 4.27 TMap memory. The FName hash formula is checked against the existing entries before inserting | `RegionNames.cpp` |

## 4. The terrain functions

Terrain2 normally calls compiled functions (`____ModuleEntryPoint_<Name>…`) stored in `UProceduralModifier`.
The library puts its own there (`Generators.cpp`). The engine passes no "which biome" argument, so every
biome, planet and placement gets its own template instance that reads its row of a table.

| slot | ABI (4 voxels at a time) | ours |
|---|---|---|
| `+0x90` BiomeWeight | `__m128 (dx*, dy*, dz*, ctx)` | your `Weight` for each lane, divided by the sum over the planet's biomes |
| `+0x98` Height | `__m128 (dx*, dy*, dz*, ctx)` | your `Height` |
| `+0x88` Entry, surface | `void (px*,py*,pz*, dx*,dy*,dz*, __m128 out[2], ctx)`: `density += 2·clamp(out[0]·w)`, `out[1]` = palette index | colour from `PickColor`, plus the top of the entrance tunnels |
| `+0x88` Entry, underground | same, but `density -= (1 − out[0])·w` | cave shape, roof, core, entrances |
| placement density | same, `out[0]` = chance per candidate spot | patch noise, or your `Custom` |

`ctx + 0x00` is the voxel size; `ctx + 0x18` points to the noise tables, and the planet seed is at `+0x19000` inside them.
The engine adds `weight × height` over all biomes. With equal priorities it leaves the weights as they are. The
material comes from the layer with the highest weight.

Placements: `UProceduralModifier.m_compiledPlacements` (`+0x70`) is a TArray of `{ObjPl asset, density fn}`. The mask at `+0x80`
is the OR of `1 << asset+0x48`. For each candidate spot the engine draws a random number and keeps the spot if
that number is below `out[0] × layer weight`.

## 5. Things learned the hard way

* **Geysers**: being launched by `ObjPl_Flats_Geysers_01` on a spawned planet crashed the game in
  `UAstroPlayMontageTask::OnAnimInitialized` (`0x1418B1720`), which reads element 0 of an empty array. It is a
  stock bug; the geyser animation triggers it. Leave geysers out.
* **Start markers**: keeping `StartingPointCandidateMarker` (or `IsStartingPlanet`) made new players start on the spawned planet.
* **Moving a planet** moves where its surface is in the level. A save made on the planet then puts the player in empty space.
* **UE4SS `FScriptMap`** could not be used on `PlanetToBiomeNameMap`: the value offset was wrong for the enum
  key (crash), and the property hash callbacks hung. That is why the library writes the map directly.
* **`RC::Color`**: UE4SS puts a `Color` namespace in scope, so the library's colour type is called `LinearColor`.

## 6. Several planet mods

One core serves all of them:
* **hook**: one, installed by the core;
* **planets**: each one needs a free slot. If a slot is already taken by another solar body, the next free one is
  used and a warning is logged;
* **names**: biome and cave names must be unique across mods; the core refuses a planet that reuses one.
  Palette entries are named `<biome>/<colour>`, so two mods never share an entry. There are 128 regular entries in total;
* **object names**: modifiers on stock planets are named after the mod folder;
* **limits** (planets, biomes, placements) are shared, see API.md.

## What is tested

The engine code is a rewrite of the CustomBiome prototype (v0.1 to v0.6.2, December 2026). Tested in game **through the prototype**:

| feature | tested |
|---|---|
| spawn, orbit, map, flying there, landing, gateway registration | yes |
| no walking jitter (slot 0) | yes |
| 3 biomes: weights, heights, palette colours, region names | yes |
| caves: built-in caverns and tunnels, 40 entrances, colours, decoration | yes |
| plant / rock / resource placements on a spawned planet | yes |
| atmosphere (fog fix), Exotic clouds, auroras | yes |
| **Astro-YLib in game** (core + planet mod) | **not yet**: both compile; loading the demo DLL through the C interface outside the game gives exactly the prototype's terrain |
| `Stock::AddPlacement` | no |
| custom `CaveSettings::Shape`, custom `Placement::Custom` | no |
| slots 1 to 6, two planet mods at once | no |
| templates other than Terran, cloud sets other than Exotic | no |

## After a game update

Only the core changes; planet mods stay as they are.

1. The log says `unknown game build`. Get the new TimeDateStamp.
2. Find every RVA and offset in `src/Layout.hpp` again (the prologue bytes help you find the functions), and update `ExpectedTimeDateStamp`.
3. Reflected fields are looked up by name and survive most updates. The raw offsets are checked against reflection where possible.
4. If assets moved (`NOT LOADED` lines), fix their paths in `src/Catalog.cpp`.
5. Release the core. Players update only `Mods/AstroYLib/`.
