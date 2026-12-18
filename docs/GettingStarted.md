# Getting started

This page takes you from nothing to a new planet in your game. It takes about an hour, and most of that is the
first RE-UE4SS build.

## 1. Tools

* **Visual Studio 2022** with the *Desktop development with C++* workload
* **CMake** 3.22 or newer (in PATH)
* **Rust** (`rustup`, stable toolchain): RE-UE4SS uses it for its signature scanner
* **Git**
* A **GitHub account linked to an Epic Games account**: RE-UE4SS pulls Epic's Unreal headers from a private repository
  ([how to link them](https://www.unrealengine.com/en-US/ue-on-github))

## 2. Workspace

UE4SS C++ mods are built together with RE-UE4SS. Make a folder like this:

```
MyMods/
  CMakeLists.txt          <- you write this (below)
  RE-UE4SS/               <- git clone --recursive https://github.com/UE4SS-RE/RE-UE4SS.git
  Astro-YLib/             <- git clone https://github.com/yozozchomutova/Astro-YLib.git
  MyPlanetMod/
    CMakeLists.txt
    src/dllmain.cpp
```

`MyMods/CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.22)
project(MyMods)

add_subdirectory(RE-UE4SS)
add_subdirectory(Astro-YLib)
add_subdirectory(MyPlanetMod)
```

`MyMods/MyPlanetMod/CMakeLists.txt`:

```cmake
add_library(MyPlanetMod SHARED src/dllmain.cpp)
target_link_libraries(MyPlanetMod PRIVATE AstroYLib)
```

## 3. Your first planet

`MyMods/MyPlanetMod/src/dllmain.cpp`:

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

class MyPlanetMod : public YLib::Mod
{
public:
    MyPlanetMod() : Mod(L"MyPlanetMod", L"1.0.0", L"Me", L"An orange desert planet") {}

    void Setup() override
    {
        Planet& P = AddPlanet(L"Ember");
        P.Seed          = 1234;
        P.OrbitDistance = 2200000.0;   // between Atrox and Calidor
        P.OrbitAngle    = 90.0;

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
};

YLIB_MOD(MyPlanetMod)
```

## 4. Build

From `MyMods/`:

```powershell
cmake -S . -B build
cmake --build build --config Game__Shipping__Win64 --target MyPlanetMod
```

The first build compiles RE-UE4SS too and takes a while. After that, only your files are rebuilt.
The result is `build/MyPlanetMod/Game__Shipping__Win64/MyPlanetMod.dll`.

You can also open `build/MyMods.sln` in Visual Studio, pick the `Game__Shipping__Win64` configuration and build there.

## 5. Install

**Plain UE4SS:** copy the DLL to

```
<ASTRONEER>\Astro\Binaries\Win64\ue4ss\Mods\MyPlanetMod\dlls\main.dll
```

and create an empty `enabled.txt` next to `dlls\`. The game folder is usually `C:\Program Files (x86)\Steam\steamapps\common\ASTRONEER`.

**AstroModLoader project:** put it at `<project>\UE4SS\dlls\main.dll` and set `"enable_ue4ss": true` in `metadata.json`.

## 6. Check it

Start the game, load a save, and open the UE4SS console or `UE4SS.log`. You should see:

```
[YLib:MyPlanetMod] YLib 0.1.0 ready: 1 planet(s), 1 biome(s), 2 placement(s), 0 stock change(s)
[YLib:MyPlanetMod] Ember: spawned T2_Planet_Terran_C_... at (500000, 870000, 0), orbit 2200000 around the sun
[YLib:MyPlanetMod] registered in SolarSystem (...)
[YLib:MyPlanetMod] gateways: added to BP_AstroGameMode_C_..., game state updated
[YLib:MyPlanetMod] Ember: biome Ember_Dunes ("Ember Dunes") added
[YLib:MyPlanetMod] Ember: planet ready, 1 surface biomes, seed 1234
```

Every problem is logged with the same prefix. Lines with `NOT LOADED` or `not found` say what was skipped.

## Tips

* **Biome names must be unique across all mods.** Prefix them (`Ember_Dunes`). The same goes for planet names.
* **Heights**: keep `Planet::LowestGround` / `HighestGround` around the range your height functions produce.
  The engine uses them to skip empty space, and the caves use them to join the surface.
* **Saves** store the player position in level coordinates. If you change `Planet::Slot`, a player saved on
  your planet ends up in empty space. Keep the slot fixed once you release.
* **More biomes**: give each one a `Weight` function. Weights don't need to add up to anything: the library divides by
  their sum. A biome with a weight 3 times higher than another gets 75 % of the blend.
* **Look at the demo** (Astro-YPlanetTest): it uses almost every feature.
* **Threads**: terrain functions run on many threads at once. Only use their argument and constants inside them.
