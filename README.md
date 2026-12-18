# Astro-YLib

A simple way to add planets to **ASTRONEER** with [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS). You describe a
planet, its biomes, caves, sky, plants and resources, and Astro-YLib builds it in the running game.
You don't need asset edits, a modding kit or reverse engineering.

```cpp
#include <YLib/YLib.hpp>
using namespace YLib;

static void Setup()
{
    Planet& P = AddPlanet(L"Rosa");
    P.Seed = 42;

    Biome& Hills = P.AddBiome(L"Rosa_Hills", L"Pink Hills");
    Hills.Height = [](const Point& At) { return 1200.0f * Noise::Sphere(At, 8.0f, 1); };
    Hills.AddColor(L"Pink", {1.0f, 0.45f, 0.70f});
    Hills.Add({Assets::Plants::ExoticGrass, 3000.0f, 0.45f, 0.15f});   // grass in patches
    Hills.Add(Resources::Deposits(Resource::Laterite));                 // rare laterite

    P.Caves.AddColor(L"Rock", {0.30f, 0.10f, 0.25f});
    P.Sky.FogColorFloor = LinearColor{1.0f, 0.5f, 0.8f};
}
YLIB_PLANET_MOD(Setup)
```

Load a save and a new planet orbits the sun. You can fly there with the shuttle and land.

## Two parts: the core and planet mods

```
ue4ss/Mods/
  AstroYLib/                  the core (this repository): a UE4SS C++ mod
    dlls/main.dll
    enabled.txt
  MyPlanets/                  a planet mod: a plain DLL, loaded by the core
    ylib/MyPlanets.dll
```

* **The core** is the only part that knows the game's memory layout and addresses. When ASTRONEER updates
  and something moves, only the core needs a fix. Planet mods keep working without being rebuilt.
* **Planet mods** talk to the core through a small, versioned C interface ([YLibApi.h](include/YLib/YLibApi.h)).
  They need only this repository's `include/` folder and a C++ compiler: **no UE4SS, no RE-UE4SS, no Rust,
  no Epic-linked GitHub account**. A planet mod DLL is about 170 KB and depends on nothing but Windows.
* Asset names (`Assets::Plants::RoundReed`, `Resource::Laterite`, cloud sets) are catalog names that the core
  turns into game paths, so a moved asset is also fixed in the core only.

For players: install the core once, then any number of planet mods. A mod manager that handles dependencies
can install the core for them.

## What it can do

| | |
|---|---|
| **New planets** | spawned next to the stock ones, on their own orbit, with any size, seed and name. Each one is registered with the solar system and the gateway system |
| **Biomes** | up to 16 per planet. You write 3 small functions per biome: *where* it is, its *height* and its *colour*. The core balances the biome weights for you |
| **Colours** | any RGB colour; the core adds it to the terrain palette |
| **Caves** | built-in caverns, tunnels and sloped entrances from the surface, all adjustable. You can also write your own cave shape function |
| **Plants, rocks, resources** | any stock object placement, in noise patches or with your own density function |
| **Sky** | atmosphere and fog colours, clouds (scaled to the planet), aurora rings |
| **HUD** | "Region - *your biome name*" |
| **Stock planets** *(experimental)* | add resources or plants to a biome of Sylva, Calidor, Glacio and the others |
| **Several planet mods** | one core, one hook; each planet takes a free spot. Biome names are checked to be unique across mods |

## Requirements

* ASTRONEER on Windows. The core is made for **this exact build**: `Astro-Win64-Shipping.exe` with
  TimeDateStamp `0x6AF45078` (UE 4.27). On any other build it logs an error and does nothing. It does not crash.
* [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) installed in the game, the same version the core was built
  against (`experimental-latest-739`, commit `2352d15`). In `UE4SS-settings.ini`, set
  `[EngineVersionOverride] MajorVersion = 4`, `MinorVersion = 27`.

**To build a planet mod:** Visual Studio 2022 (*Desktop development with C++*) and CMake 3.22+. See
[docs/GettingStarted.md](docs/GettingStarted.md).

**To build the core:** additionally Rust and Git, and a GitHub account linked to an Epic Games account
(RE-UE4SS's Unreal submodule is private). RE-UE4SS is a git submodule of this repository, pinned to `2352d15`.
Run `build.bat`: it fetches the submodule on the first run and leaves a ready mod folder in `build\Mods\AstroYLib\`.

## Documentation

* **[docs/GettingStarted.md](docs/GettingStarted.md)**: make your first planet mod, build it, install it.
* **[docs/API.md](docs/API.md)**: every type, field and function.
* **[docs/HowItWorks.md](docs/HowItWorks.md)**: the core/mod split, what the core does inside the engine, every
  address it uses, what has been tested in game, and what to do after a game update.
* **Astro-YPlanetTest** (separate repository): a complete demo planet mod (3 biomes, caves, plants, resources, sky).

## Layout

```
include/YLib/YLib.hpp        the one header a planet mod includes
include/YLib/YLibApi.h       the C interface between core and planet mods (versioned)
include/YLib/PlanetMod.hpp   AddPlanet, Stock::AddPlacement, YLIB_PLANET_MOD
include/YLib/Planet.hpp      Planet, Biome, CaveSettings, SkySettings, Placement
include/YLib/Noise.hpp       noise helpers for terrain functions
include/YLib/Assets.hpp      catalog names of stock plants, rocks, clouds and resources
include/YLib/Stock.hpp       the stock planets (for experimental changes)
src/                         the core (UE4SS mod): engine code, addresses, asset catalog
RE-UE4SS/                    submodule, only needed to build the core
```

## Status

Version 0.2.0 splits the library into a core and planet mods. The engine code is the CustomBiome prototype
(v0.6.2), whose features were tested in game: the spawn, orbit, landing, biomes, palette colours, caves and
entrances, placements, region names, atmosphere, clouds and auroras. **Astro-YLib itself has not been run in
game yet.** It compiles, and an offline test shows that the demo planet's terrain, passed through the C
interface, is identical to the prototype's. These have never been tested: `Stock::AddPlacement`, custom cave
shapes, planet slots other than 0, cloud sets other than Exotic, and two planet mods at the same time.
See [docs/HowItWorks.md](docs/HowItWorks.md#what-is-tested).

## License

GPL-3.0, see [LICENSE](LICENSE).
