# Astro-YLib

A simple C++ layer for **ASTRONEER** [UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) mods. You describe a
planet, its biomes, caves, sky, plants and resources, and the library builds it in the running game.
You don't need asset edits, a modding kit or reverse engineering.

```cpp
#include <YLib/YLib.hpp>
using namespace YLib;

class MyPlanets : public YLib::Mod
{
public:
    MyPlanets() : Mod(L"MyPlanets", L"1.0.0", L"Me") {}

    void Setup() override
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
};
YLIB_MOD(MyPlanets)
```

Load a save and a new planet orbits the sun. You can fly there with the shuttle and land.

## What it can do

| | |
|---|---|
| **New planets** | spawned next to the stock ones, on their own orbit, with any size, seed and name. Each one is registered with the solar system and the gateway system |
| **Biomes** | as many as you like (up to 16 per planet). You write 3 small functions per biome: *where* it is, its *height* and its *colour*. The library balances the biome weights for you |
| **Colours** | any RGB colour; the library adds it to the terrain palette |
| **Caves** | built-in caverns, tunnels and sloped entrances from the surface, all adjustable. You can also write your own cave shape function |
| **Plants, rocks, resources** | any stock object placement, in noise patches or with your own density function |
| **Sky** | atmosphere and fog colours, clouds (scaled to the planet), aurora rings |
| **HUD** | "Region - *your biome name*" |
| **Stock planets** *(experimental)* | add resources or plants to a biome of Sylva, Calidor, Glacio and the others |
| **Several mods at once** | each mod brings its own copy of the library; the hooks chain, and planets take free slots |

## Requirements

* ASTRONEER on Windows. The library is made for **this exact build**: `Astro-Win64-Shipping.exe` with
  TimeDateStamp `0x6AF45078` (UE 4.27). On any other build it logs an error and does nothing. It does not crash.
* [RE-UE4SS](https://github.com/UE4SS-RE/RE-UE4SS) 3.x installed in the game. In `UE4SS-settings.ini`, set
  `[EngineVersionOverride] MajorVersion = 4`, `MinorVersion = 27`.
* To build: Visual Studio 2022 (Desktop development with C++), CMake 3.22+, Rust (RE-UE4SS needs it), and
  a RE-UE4SS source checkout. RE-UE4SS's Unreal submodule is private: your GitHub account must be linked to an Epic Games account.
  RE-UE4SS is a git submodule pinned to the tested commit `2352d15`: clone with
  `git clone --recursive`, or just run `build.bat`, which fetches it and builds the library.
  Mods next to this folder can reuse that checkout.

## Documentation

* **[docs/GettingStarted.md](docs/GettingStarted.md)**: set up the build, make your first planet, and install it.
* **[docs/API.md](docs/API.md)**: every type, field and function.
* **[docs/HowItWorks.md](docs/HowItWorks.md)**: what the library does inside the engine, every address it
  uses, and what has been tested in game.
* **Astro-YPlanetTest** (separate repository): a complete demo planet (3 biomes, caves, plants, resources, sky).

## Layout

```
include/YLib/YLib.hpp        the one header to include
include/YLib/Planet.hpp      Planet, Biome, CaveSettings, SkySettings, Placement
include/YLib/Noise.hpp       noise helpers for terrain functions
include/YLib/Assets.hpp      stock asset paths (plants, rocks, clouds) and resources
include/YLib/Stock.hpp       changes to stock planets (experimental)
include/YLib/Mod.hpp         YLib::Mod base class and YLIB_MOD()
include/YLib/Advanced/       raw memory layout and native helpers, for going further
src/                         the implementation
```

## Status

Version 0.1.0 is the CustomBiome prototype (v0.6.2), cleaned up and turned into a library. The prototype's
features were tested in game: the spawn, orbit, landing, biomes, palette colours, caves and entrances,
placements, region names, atmosphere, clouds and auroras. **The library build itself has not been run in game
yet.** It compiles, and an offline test shows that the demo planet's terrain is identical to the prototype's.
These have never been tested: `Stock::AddPlacement`, custom cave shapes,
planet slots other than 0, cloud sets other than Exotic, templates other than Sylva, and two YLib mods at
the same time. See [docs/HowItWorks.md](docs/HowItWorks.md#what-is-tested).

## License

GPL-3.0, see [LICENSE](LICENSE).
