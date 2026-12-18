/*
 * YLib/Planet.hpp - describe a new planet; the library builds it in the game.
 *
 *     YLib::Planet& P = YLib::AddPlanet(L"Magenta");
 *     P.Seed = 7777;
 *     YLib::Biome& Hills = P.AddBiome(L"Magenta_Hills", L"Pink Hills");
 *     Hills.Height = [](const YLib::Point& At) { return 800.0f * YLib::Noise::Sphere(At, 10.0f, 1); };
 *     Hills.AddColor(L"Pink", {1.0f, 0.4f, 0.7f});
 *
 * Fill everything in before YLib::Start() (YLib::Mod does that for you in Setup()). The planet is
 * spawned when stock Sylva (Terran) first ticks in a world, which is every time a save is loaded.
 *
 * See docs/API.md for every field, docs/HowItWorks.md for what happens in the engine.
 */
#pragma once

#include "Types.hpp"

#include <deque>
#include <optional>
#include <string>
#include <vector>

#define YLIB_VERSION L"0.1.0"

namespace YLib
{
    // ---- terrain functions ----------------------------------------------------------------------
    // Plain functions or capture-less lambdas. They run on worker threads: see Point in Types.hpp.

    // How much a biome wants this spot (>= 0). The library divides by the sum over all biomes of the
    // planet, so the weights always add up to 1: you never have to balance them yourself.
    using WeightFunction = float (*)(const Point& At);

    // Ground height at this direction, in cm above (or below, if negative) Planet::Radius.
    using HeightFunction = float (*)(const Point& At);

    // Which of the biome's Colors to paint here: an index into Biome::Colors.
    using ColorFunction = int (*)(const Point& At);

    // Chance (0..1) that a candidate spot gets the object.
    using DensityFunction = float (*)(const Point& At);

    // Result of a cave shape function: Distance in cm, positive inside rock, negative in the cave
    // (0 is the cave wall). Keep it roughly a real distance for smooth walls. Color: index into CaveSettings::Colors.
    struct CaveSample
    {
        float Distance = 1.0f;
        int   Color    = 0;
    };
    using CaveFunction = CaveSample (*)(const Point& At);

    // ---- placements: plants, rocks, resources -----------------------------------------------------
    // The asset (an ObjPl_* object placement) decides WHAT spawns and how far apart. These numbers
    // decide WHERE. The asset must already be loaded by the game, which is true for everything a stock
    // planet uses (see Assets.hpp). Missing assets are skipped with a log line.
    struct Placement
    {
        std::wstring Asset;             // object path, e.g. YLib::Assets::Plants::RoundReed
        float PatchSize = 0.0f;         // size of the patches in cm. 0 = no patches: the same everywhere
        float Threshold = 0.5f;         // patches cover the spots where the 0..1 noise is above this
                                        // (0.5 = about half of the ground, 0.86 = about 2 %)
        float Density   = 0.1f;         // chance that a candidate spot inside a patch gets the object
        DensityFunction Custom = nullptr; // optional: your own chance per spot; replaces the 3 values above
    };

    // ---- biome -------------------------------------------------------------------------------------
    struct Biome
    {
        // Internal name; also the key of the HUD region name. Must be unique across all mods:
        // prefix it with your planet or mod name ("Magenta_Forest").
        std::wstring Name;
        std::wstring RegionName;       // shown on the HUD as "Region - <RegionName>"

        WeightFunction Weight    = nullptr; // where the biome is. nullptr = 1 everywhere
        HeightFunction Height    = nullptr; // its ground shape. nullptr = flat (0)
        ColorFunction  PickColor = nullptr; // which colour where. nullptr = Colors[0]

        std::vector<NamedColor> Colors;     // empty = the template's grass colour
        std::vector<Placement>  Placements;

        Biome& AddColor(const std::wstring& ColorName, LinearColor Value);
        Biome& Add(const Placement& What);
    };

    // ---- caves ---------------------------------------------------------------------------------------
    // Everything below the topsoil (crust, mantle and core layers of the template) is replaced.
    struct CaveSettings
    {
        std::wstring Name;              // internal name (default: "<planet>_Caves")
        std::wstring RegionName = L"Caves";

        // Shape. nullptr = the built-in caverns + winding tunnels, set up by the numbers below.
        CaveFunction Shape = nullptr;
        float CavernSize      = 4000.0f;  // size of the round caverns, cm
        float CavernThreshold = 0.68f;    // 0..1, higher = fewer caverns
        float TunnelSize      = 4500.0f;  // size of the tunnel network, cm
        float TunnelWidth     = 0.065f;   // in noise units, larger = wider tunnels

        // Kept solid, whatever Shape returns.
        float RoofThickness   = 800.0f;   // rock between the topsoil and the caves
        float SolidCoreRadius = 25000.0f; // nothing below this distance from the centre

        // Entrances: straight sloped tunnels from the surface down into a round chamber.
        int   EntranceCount  = 40;        // 0 = none. Spread evenly over the planet
        float EntranceRadius = 450.0f;
        float EntranceTop    = 2400.0f;   // start this far above Planet::Radius (keep it above HighestGround)
        float EntranceDepth  = 9000.0f;   // end this far below it, ...
        float EntranceSlope  = 1.5f;      // horizontal distance per unit of depth (1.5 = 34 degrees)
        float ChamberRadius  = 1400.0f;   // ... in a chamber this big

        // Colors[0] = caverns, Colors[1] = tunnels (built-in shape). Empty = the template's colour.
        std::vector<NamedColor> Colors;
        std::vector<Placement>  Placements;

        CaveSettings& AddColor(const std::wstring& ColorName, LinearColor Value);
        CaveSettings& Add(const Placement& What);
    };

    // ---- sky ------------------------------------------------------------------------------------------
    struct Aurora
    {
        double Pitch = 0.0, Yaw = 0.0;    // orientation of the ring, degrees
        LinearColor Primary, Secondary;
    };

    // Everything is optional: an unset value keeps the template planet's (Sylva's) value.
    struct SkySettings
    {
        std::optional<LinearColor> DaytimeSkyColor, NightSkyColor;
        std::optional<LinearColor> FogColorCeiling, FogColorFloor;          // top of the atmosphere / near the ground
        std::optional<LinearColor> FogColorNightCeiling, FogColorNightFloor;
        std::optional<LinearColor> FogColorUnderground, FogSunHaloColor;
        std::optional<float> FogAtmosphereHeight;    // fog starts this far above the ground radius, cm
        std::optional<float> FogAtmosphereThickness; // Sylva: 30000
        std::optional<float> FogFalloff;             // Sylva: 60000
        std::optional<float> FogMaxOpacity;          // Sylva: 0.5
        std::optional<float> FogSunHaloIntensity;
        std::optional<float> NightSkyIntensity;

        // Cloud blueprints (YLib::Assets::Clouds). Empty = no clouds. They are scaled to the planet radius.
        std::wstring Clouds;          // seen from the ground
        std::wstring ProxyClouds;     // seen from space
        std::optional<LinearColor> CloudColor;

        // Aurora rings, always on. Empty = none.
        std::wstring AuroraClass;     // YLib::Assets::Clouds::Aurora...
        std::vector<Aurora> Auroras;
    };

    // ---- planet template ----------------------------------------------------------------------------------
    // The stock planet blueprint the new planet is copied from. Only Terran (Sylva) is tested.
    struct PlanetTemplate
    {
        const wchar_t* ClassPath;      // the blueprint class
        const wchar_t* VoxelComponent; // name of its UVoxelVolumeComponent
        const wchar_t* Biome;          // surface biome whose layers our biomes are copied from
        const wchar_t* PaletteEntry;   // palette entry copied for our colours (surface type, hardness)
        const wchar_t* CaveRegionKey;  // an underground biome name of the template (for the region-name table)
        double         CloudRadius;    // radius the stock cloud meshes were modelled for
    };

    namespace Templates
    {
        extern const PlanetTemplate Terran;
    }

    // ---- planet ---------------------------------------------------------------------------------------------
    struct Planet
    {
        std::wstring Name = L"New Planet"; // shown on the planet itself (some UI still says "Sylva")
        int32_t      Seed = 1;

        const PlanetTemplate* Template = &Templates::Terran;

        // Size. Sylva is 120000; 60000 (Desolo's size) is tested. Keep it at most about 80000.
        float Radius       = 60000.0f;
        float TopsoilDepth = 0.08f;     // part of the radius that belongs to the surface biomes
        float WorldSize    = 140000.0f; // used for shuttle and camera distances

        // Orbit around the sun, in cm. Stock: Atrox 1.36M, Calidor 3.13M, Sylva 4.36M, Vesania 6.86M, Glacio 8.36M.
        double OrbitDistance = 5600000.0;
        double OrbitAngle    = 180.0;   // degrees around the sun, measured from Sylva (180 = opposite side)

        // Where in the level the planet actually stands (you walk there; only its image is on the orbit).
        // An index into a table of free spots. Every planet, also of other mods, needs its own.
        // Keep it the same between versions: saves store the player position in level coordinates.
        int Slot = 0;

        // Range of the ground height your biomes produce (cm, relative to Radius). Used for engine
        // culling hints and to join the caves to the surface. Make it at least as wide as your heights.
        float LowestGround  = -1500.0f;
        float HighestGround = 1800.0f;

        std::deque<Biome> Biomes;   // at least one. deque: references from AddBiome stay valid
        CaveSettings      Caves;
        SkySettings       Sky;

        // Planet-wide actors of the template that are kept (matched against their class path).
        // The shuttle needs the landing pads. Everything else (POIs, gateway chambers, start markers) goes.
        std::vector<std::wstring> KeepGlobalActors{L"NaturalLandingPad"};

        Biome& AddBiome(const std::wstring& BiomeName, const std::wstring& RegionName);
    };

    // Registers a new planet. Call before Start(). The reference stays valid for the whole run.
    Planet& AddPlanet(const std::wstring& Name);

    // Installs the hook and builds everything registered so far. Call once, from on_unreal_init.
    // ModName is used in log lines ("[YLib:ModName] ...").
    // Returns false if the game build is unknown (then the library does nothing at all).
    bool Start(const wchar_t* ModName);

    // Removes the hook again (mod unload).
    void Stop();
}
