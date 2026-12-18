# Getting started

This page takes you from nothing to a new planet in your game. A planet mod needs only Visual Studio and
CMake: you do not build UE4SS or the Astro-YLib core yourself (you and your players install a released core).

## 1. Tools

* **Visual Studio 2022** with the *Desktop development with C++* workload
* **CMake** 3.22 or newer (in PATH)
* **Git** (or download this repository as a ZIP)

## 2. Folders

```
MyMods/
  Astro-YLib/             <- git clone https://github.com/yozozchomutova/Astro-YLib.git
                             (no --recursive needed: planet mods only use include/)
  MyPlanetMod/
    CMakeLists.txt
    build.bat
    src/dllmain.cpp
```

`MyPlanetMod/CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.22)
project(MyPlanetMod CXX)

set(YLIB_BUILD_CORE OFF CACHE BOOL "" FORCE)      # only the headers
add_subdirectory(../Astro-YLib Astro-YLib)

add_library(MyPlanetMod SHARED src/dllmain.cpp)
target_link_libraries(MyPlanetMod PRIVATE AstroYLibSDK)
set_property(TARGET MyPlanetMod PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")   # no extra DLLs needed
```

`MyPlanetMod/build.bat`:

```bat
@echo off
cd /d "%~dp0"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 || exit /b 1
cmake --build build --config Release || exit /b 1
```

Astro-YPlanetTest's `CMakeLists.txt` and `build.bat` are a complete version of these, with a ready-to-copy
`build\Mods\` folder.

## 3. Your first planet

`MyPlanetMod/src/dllmain.cpp`:

```cpp
#include <YLib/YLib.hpp>
using namespace YLib;

// Terrain functions: plain functions, called for every point of the planet.
static float DunesHeight(const Point& At)
{
    return 600.0f * Noise::Sphere(At, 12.0f, 1)    // big dunes (cm)
         + 100.0f * Noise::Sphere(At, 60.0f, 2);   // ripples
}

static int DunesColor(const Point& At)
{
    return Noise::Sphere(At, 30.0f, 3) > 0.55f ? 1 : 0;   // index into the colour list
}

static void Setup()
{
    Planet& P = AddPlanet(L"Ember");
    P.Seed          = 1234;
    P.OrbitDistance = 2200000.0;   // between Atrox and Calidor
    P.OrbitAngle    = 90.0;
    P.Slot          = 3;           // its own spot in the level (another mod may use 0)

    Biome& Dunes = P.AddBiome(L"Ember_Dunes", L"Ember Dunes");
    Dunes.Height    = DunesHeight;
    Dunes.PickColor = DunesColor;
    Dunes.AddColor(L"Sand", {0.90f, 0.45f, 0.10f})
         .AddColor(L"Dark", {0.55f, 0.20f, 0.05f});
    Dunes.Add({Assets::Rocks::TundraRockBud, 9000.0f, 0.6f, 0.1f});
    Dunes.Add(Resources::Deposits(Resource::Hematite));

    P.Caves.RegionName = L"Ember Caves";
    P.Caves.AddColor(L"Basalt", {0.15f, 0.08f, 0.06f});

    P.Sky.FogColorFloor   = LinearColor{1.0f, 0.55f, 0.25f};
    P.Sky.FogColorCeiling = LinearColor{0.6f, 0.15f, 0.05f};
}

YLIB_PLANET_MOD(Setup)
```

## 4. Build

Run `build.bat`. It takes a few seconds. The result is `build\Release\MyPlanetMod.dll`.

## 5. Install

The game's UE4SS mods folder is `<ASTRONEER>\Astro\Binaries\Win64\ue4ss\Mods\` (the game folder is usually
`C:\Program Files (x86)\Steam\steamapps\common\ASTRONEER`).

1. **The core**, once: copy a released `AstroYLib` folder (or `Astro-YLib\build\Mods\AstroYLib\` if you built it)
   to `Mods\AstroYLib\`. It contains `dlls\main.dll` and `enabled.txt`.
2. **Your mod:** copy the DLL to `Mods\MyPlanetMod\ylib\MyPlanetMod.dll`.

The core loads every DLL in `Mods\<any folder>\ylib\`. To switch a planet mod off, put an empty `disabled.txt`
in its folder, or add `MyPlanetMod : 0` to `Mods\mods.txt`. Planet mods need no `enabled.txt`.

## 6. Check it

Start the game, load a save, and open the UE4SS console or `UE4SS.log`. You should see:

```
[YLib:MyPlanetMod] planet Ember: 1 biome(s)
[YLib:MyPlanetMod] MyPlanetMod.dll registered
[YLib] 1 planet mod DLL(s) found in ...\ue4ss\Mods
[YLib] core 0.2.0 ready: 1 planet(s), 1 biome(s), 2 placement(s), 0 stock change(s)
[YLib] Ember: spawned T2_Planet_Terran_C_... at (...), orbit 2200000 around the sun
...
[YLib] Ember: planet ready, 1 surface biomes, seed 1234
```

Problems are logged too: `[YLib:<mod>]` for what your mod handed over, `[YLib]` for what happened in the game.
Lines with `NOT LOADED`, `not found` or `refused` say what was skipped.

## Tips

* **Biome names must be unique across all mods.** Prefix them (`Ember_Dunes`). The core refuses a planet
  whose biome or cave name is already taken.
* **Heights**: keep `Planet::LowestGround` / `HighestGround` around the range your height functions produce.
  The engine uses them to skip empty space, and the caves use them to join the surface.
* **Slots and saves**: saves store the player position in level coordinates. If you change `Planet::Slot`, a
  player saved on your planet ends up in empty space. Keep the slot fixed once you release.
* **More biomes**: give each one a `Weight` function. Weights don't need to add up to anything: the core divides
  by their sum. A biome with a weight 3 times higher than another gets 75 % of the blend.
* **Asset names**: use the names in `Assets.hpp`. A raw `/Game/...` path works too, but if a game update moves
  that asset, only names are fixed by a core update.
* **Look at the demo** (Astro-YPlanetTest): it uses almost every feature.
* **Threads**: terrain functions run on many threads at once. Only use their argument and constants inside them.
* **Never unloaded**: the engine calls your terrain functions until the game closes, so the core never unloads
  a planet mod. Restart the game to load a new build of it.
