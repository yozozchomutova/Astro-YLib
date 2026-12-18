# API reference

Everything is in namespace `YLib`. Include `<YLib/YLib.hpp>`.
Units are Unreal units (100 = 1 m), angles are degrees, and colours are linear RGB from 0 to 1.

* [Setup](#setup): `Mod`, `YLIB_MOD`, `Start`, `Stop`
* [Planet](#planet)
* [Biome](#biome)
* [Terrain functions and `Point`](#terrain-functions-and-point)
* [Noise](#noise)
* [CaveSettings](#cavesettings)
* [SkySettings](#skysettings)
* [Placement, Assets and Resources](#placement-assets-and-resources)
* [Stock planets](#stock-planets-experimental)
* [Advanced](#advanced)
* [Limits](#limits)

---

## Setup

```cpp
class MyMod : public YLib::Mod
{
public:
    MyMod() : Mod(L"MyMod", L"1.0.0", L"Author", L"Description") {}
    void Setup() override { /* AddPlanet, Stock::AddPlacement ... */ }
};
YLIB_MOD(MyMod)
```

| | |
|---|---|
| `class Mod : RC::CppUserModBase` | Calls your `Setup()` and then `Start()` when Unreal is ready (`on_unreal_init`). Calls `Stop()` when the mod is unloaded. |
| `YLIB_MOD(Class)` | Exports `start_mod` / `uninstall_mod`, the two functions UE4SS looks for. |
| `bool Start(const wchar_t* ModName)` | If you use your own `CppUserModBase`, call this in `on_unreal_init` after you register everything. It returns false on an unknown game build. |
| `void Stop()` | Removes the hook. |

Register everything **before** `Start()`. Changes made after that are ignored.

---

## Planet

```cpp
Planet& P = AddPlanet(L"Magenta");
```

`AddPlanet` returns a reference that stays valid for the whole run.

| field | default | meaning |
|---|---|---|
| `Name` | | display name of the planet (some UI still shows "Sylva": the game knows the planet by its template's identifier) |
| `Seed` | 1 | passed to every terrain function as `Point::Seed` |
| `Template` | `&Templates::Terran` | the stock blueprint the planet is copied from. Only Terran is tested |
| `Radius` | 60000 | ground radius. Sylva has 120000. Keep it at most about 80000 |
| `TopsoilDepth` | 0.08 | fraction of the radius that belongs to the surface biomes. The caves start below it |
| `WorldSize` | 140000 | used for shuttle and camera distances |
| `OrbitDistance` | 5 600 000 | distance from the sun. Stock planets: Atrox 1.36M, Calidor 3.13M, Sylva 4.36M, Vesania 6.86M, Glacio 8.36M |
| `OrbitAngle` | 180 | position on the orbit, in degrees from Sylva's direction |
| `Slot` | 0 | where the planet actually stands in the level (0–6). Each planet needs its own; a taken slot moves to the next free one, with a warning |
| `LowestGround`, `HighestGround` | −1500, 1800 | range of the ground height your biomes produce |
| `Biomes` | | `std::deque<Biome>`, at least one. Use `AddBiome` |
| `Caves` | | [`CaveSettings`](#cavesettings) |
| `Sky` | | [`SkySettings`](#skysettings) |
| `KeepGlobalActors` | `{L"NaturalLandingPad"}` | planet-wide template actors to keep, matched against their class path. Everything else (POIs, gateway chambers, start markers) is removed |

| method | |
|---|---|
| `Biome& AddBiome(Name, RegionName)` | adds a biome. The reference stays valid when you add more |

**Fixed for every spawned planet:** no gateway chambers or core engine, it is never the starting planet, it is
never saved (it is spawned again on every load), and it is registered with the solar system and the gateways.

---

## Biome

| field | default | meaning |
|---|---|---|
| `Name` | | internal name and the region-name key. **Must be unique across all mods**: prefix it |
| `RegionName` | | shown on the HUD as "Region - …" |
| `Weight` | `nullptr` (= 1) | `float (const Point&)`: how much the biome wants this spot (≥ 0) |
| `Height` | `nullptr` (= 0) | `float (const Point&)`: ground height in cm above `Planet::Radius` |
| `PickColor` | `nullptr` (= 0) | `int (const Point&)`: index into `Colors` |
| `Colors` | empty | `std::vector<NamedColor>`. Empty = the template's grass colour |
| `Placements` | empty | `std::vector<Placement>`: plants, rocks, resources |

| method | |
|---|---|
| `Biome& AddColor(Name, LinearColor)` | appends a colour. Chainable |
| `Biome& Add(const Placement&)` | appends a placement. Chainable |

**How weights work:** at each spot the library divides every biome's weight by the sum over the planet, so
the weights always add up to 1. The ground there is `sum(weight × height)`. The colour comes from the biome
with the highest weight. To get a sharp border, make the weights change quickly (`Noise::Smoothstep` over a narrow range).
If every weight is 0, the first biome takes the spot.

---

## Terrain functions and `Point`

```cpp
using WeightFunction  = float (*)(const Point& At);
using HeightFunction  = float (*)(const Point& At);
using ColorFunction   = int   (*)(const Point& At);
using DensityFunction = float (*)(const Point& At);
using CaveFunction    = CaveSample (*)(const Point& At);
```

These are plain functions or lambdas **without captures**. They run on many worker threads at once, so read
only `At` and constants. Don't call engine functions or change globals inside them.

| `Point` field | |
|---|---|
| `X, Y, Z` | unit direction from the planet centre (always set) |
| `PX, PY, PZ` | position relative to the planet centre, in cm. Set for colours, caves and placements; **0 in `Weight` / `Height`** |
| `Seed` | the planet seed |
| `Radius()` | distance from the centre (0 in `Weight` / `Height`) |

---

## Noise

`YLib::Noise`: deterministic and thread-safe.

| function | returns |
|---|---|
| `Sphere(At, Frequency, Salt)` | 0..1 noise over directions. Frequency = features per unit of direction: 3 = continent-sized blobs, 20 = hills, 60 = ripples |
| `Space(At, FeatureSize, Salt)` | 0..1 noise over positions (cm). Needs `PX/PY/PZ` |
| `Value(X, Y, Z, Seed)` | raw 3D value noise, 0..1, lattice spacing 1 |
| `Ridge(N)` | 1 where N = 0.5, falling to 0 at N = 0 or 1. Turns blobs into long ridges |
| `Smoothstep(E0, E1, X)` | 0 below E0, 1 above E1, smooth in between |
| `Lerp(A, B, T)` | |
| `Seed(PlanetSeed, Salt)` | mixed seed for `Value` |

Give every independent pattern its own `Salt`. Noise values cluster around 0.5, so a threshold of 0.6 already covers only a
small part of the planet.

---

## CaveSettings

`Planet::Caves`. Every underground layer of the template is replaced: crust, mantle and core.

| field | default | meaning |
|---|---|---|
| `Name` | `<planet>_Caves` | internal name and region-name key |
| `RegionName` | `Caves` | HUD text underground |
| `Shape` | `nullptr` | `CaveSample (const Point&)`: your own caves. `nullptr` = the built-in caverns and tunnels |
| `CavernSize`, `CavernThreshold` | 4000, 0.68 | built-in round caverns. A higher threshold gives fewer caverns |
| `TunnelSize`, `TunnelWidth` | 4500, 0.065 | built-in winding tunnels |
| `RoofThickness` | 800 | rock that always stays between the topsoil and the caves |
| `SolidCoreRadius` | 25000 | no caves closer to the centre than this |
| `EntranceCount` | 40 | sloped tunnels from the surface down into the caves, spread evenly. 0 = none |
| `EntranceRadius`, `ChamberRadius` | 450, 1400 | tunnel and end-chamber size |
| `EntranceTop`, `EntranceDepth`, `EntranceSlope` | 2400, 9000, 1.5 | start above / end below `Radius`, and horizontal distance per unit of depth |
| `Colors` | empty | `[0]` caverns, `[1]` tunnels (built-in), or whatever `CaveSample::Color` picks |
| `Placements` | empty | decoration and resources, only in layers above `SolidCoreRadius` |

`CaveSample { float Distance; int Color; }`: `Distance` is in cm, positive inside rock and negative inside the cave.
Keep it close to a real distance (a slope of about 1) so the walls come out smooth. The roof, the core and the
entrances are added on top of your shape.

---

## SkySettings

`Planet::Sky`. Every value is optional; an unset value keeps the template's value.

| field | |
|---|---|
| `DaytimeSkyColor`, `NightSkyColor` | light from the sky |
| `FogColorCeiling`, `FogColorFloor` | atmosphere colour at the top and near the ground |
| `FogColorNightCeiling`, `FogColorNightFloor`, `FogColorUnderground`, `FogSunHaloColor` | |
| `FogAtmosphereHeight`, `FogAtmosphereThickness`, `FogFalloff`, `FogMaxOpacity`, `FogSunHaloIntensity`, `NightSkyIntensity` | floats. Sylva: thickness 30000, falloff 60000, opacity 0.5 |
| `Clouds`, `ProxyClouds` | cloud blueprints (`Assets::Clouds::Exotic`, `ExoticProxy`, …), scaled to the planet. Empty = no clouds |
| `CloudColor` | tint |
| `AuroraClass`, `Auroras` | aurora blueprint (`Assets::Clouds::AuroraExotic`) and rings `{Pitch, Yaw, Primary, Secondary}`. Shown while the player is on the planet |

Set a colour with `Sky.FogColorFloor = LinearColor{1, 0.4, 0.7};`.

---

## Placement, Assets and Resources

```cpp
struct Placement
{
    std::wstring    Asset;          // ObjPl_* object path
    float           PatchSize = 0;  // cm, 0 = same everywhere
    float           Threshold = 0.5;// patches where the 0..1 noise is above this
    float           Density   = 0.1;// chance per candidate spot inside a patch
    DensityFunction Custom = nullptr; // replaces the three numbers above
};
Biome.Add({Assets::Plants::ExoticGrass, 2500.0f, 0.42f, 0.15f});
```

The asset decides **what** spawns and the spacing between candidate spots; the numbers decide **where**.
Thresholds: 0.42 covers most of the ground, 0.6 gives clear patches, and 0.86 is rare (about 2 %).

The asset must already be loaded. Everything a stock planet uses is loaded. Anything else is skipped and logged.
`YLib::Assets` lists the tested paths: `Plants::*`, `Rocks::*`, `Effects::SnowBillows`, `Clouds::*`.
Avoid the geysers (`ObjPl_Flats_Geysers_01`): they crashed the game on a spawned planet.

| `YLib::Resources` | |
|---|---|
| `Deposits(Resource, PatchSize = 4000, Threshold = 0.86, Density = 0.14)` | a ready-made rare-patch placement |
| `Path(Resource)` | `/Game/Planets/Resources/Grouped/ObjPl_X.ObjPl_X` |
| `Name(Resource)` | `L"Laterite"` |
| `Shuffled(Seed)` | all 14 resources in an order that depends on the seed. Deal them out to your biomes |

`enum class Resource`: Compound, Resin, Clay, Quartz, Graphite, Ammonium, Laterite, Malachite, Sphalerite,
Wolframite, Titanite, Lithium, Hematite, Astronium.

---

## Stock planets (experimental)

```cpp
Stock::AddPlacement(StockPlanet::Sylva, L"Plains", Resources::Deposits(Resource::Lithium));
```

| | |
|---|---|
| `Stock::AddPlacement(Planet, BiomeName, Placement)` | adds a placement to every layer of a surface biome (`Plains`, `Forests`, `Mountains`, `Crevasse` on Sylva) or an underground biome (`TerranCrust`, …). If the name is wrong, the log lists the planet's biomes |
| `Stock::ComponentName(Planet)` | `TerranVoxels`, `TerranMoonVoxels`, `AridVoxels`, `ExoticVoxels`, `ExoticMoonVoxels`, `TundraVoxels`, `RadiatedVoxels` |

`StockPlanet`: Sylva, Desolo, Calidor, Vesania, Novus, Glacio, Atrox. This only affects terrain that has not been
changed by the save yet.

---

## Advanced

`<YLib/Advanced/Layout.hpp>`: every offset and native address the library uses, with notes.
`<YLib/Advanced/Native.hpp>`: `ExeBase`, `ExeTimeDateStamp`, `Checked(Rva, Prologue)` (a native function,
but only if its first bytes match), `At<T>(Base, Offset)`, `RawArray` (TArray layout), `AddUninitialized`,
`AppendPointer`, `WritePointer`. See [HowItWorks.md](HowItWorks.md).

---

## Limits

These are per mod, set in `src/Internal.hpp`. Raising them only costs code size.

| | |
|---|---|
| planets | 8 |
| biomes, all planets together | 32 (16 per planet) |
| placements: biomes + caves + stock | 256 |
| cave entrances per planet | 256 |
| palette colours, all mods together | 128 minus the template's own (Sylva uses 17) |
| planet slots, all mods together | 7 |
