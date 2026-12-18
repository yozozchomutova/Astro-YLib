/*
 * Internal.hpp - state shared between the library's source files. Not part of the public API.
 *
 * Life cycle:
 *   1. CoreMod.cpp loads the planet mods; their YLib_Register() calls fill Planet / Stock definitions
 *      through the C interface (Api.cpp).
 *   2. Start() turns them into the runtime tables below and hooks UVoxelVolumeComponent::TickComponent (Hook.cpp).
 *   3. Every voxel component tick goes through Hook.cpp:
 *        stock template planet, first tick in a world -> spawn our planets (Spawner.cpp, Sky.cpp)
 *        stock planet, first tick                     -> extra placements (Stock.cpp)
 *        our planet, first tick                       -> biomes, caves, palette (Builder.cpp)
 *   4. The engine calls the functions in Generators.cpp on its worker threads while it generates terrain.
 *
 * Thread rule: everything the generators read (definitions, runtime tables) is written only on the game
 * thread before the planet generates anything, and only in place (no reallocation) after Start().
 */
#pragma once

#include <YLib/YLibApi.h>
#include <YLib/Planet.hpp>
#include <YLib/Stock.hpp>

#include "Layout.hpp"
#include "Native.hpp"

#include <DynamicOutput/DynamicOutput.hpp>

#include <xmmintrin.h>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

namespace RC::Unreal
{
    class UObject;
    class AActor;
}

namespace YLib::Internal
{
    using RC::Unreal::UObject;
    using RC::Unreal::AActor;

    // Each needs its own compiled function (the engine passes no "which one" argument), so they are
    // fixed tables. Raise the numbers if you ever need more; it only costs code size.
    constexpr int MaxPlanets         = 8;
    constexpr int MaxBiomes          = 32;  // over all planets
    constexpr int MaxBiomesPerPlanet = 16;
    constexpr int MaxPlacements      = 256; // over all planets, caves and stock changes
    constexpr int MaxEntrances       = 256; // per planet

    // ---- log ------------------------------------------------------------------------------------------
    extern std::wstring LogPrefix; // "[YLib] "

    template<typename... Args>
    void Info(const wchar_t* Format, Args... A) { RC::Output::send<RC::LogLevel::Normal>(LogPrefix + Format, A...); }
    template<typename... Args>
    void Warn(const wchar_t* Format, Args... A) { RC::Output::send<RC::LogLevel::Warning>(LogPrefix + Format, A...); }
    template<typename... Args>
    void Error(const wchar_t* Format, Args... A) { RC::Output::send<RC::LogLevel::Error>(LogPrefix + Format, A...); }

    // ---- runtime tables ------------------------------------------------------------------------------------
    struct V3 { float X, Y, Z; };

    struct Entrance
    {
        V3    A;           // upper end, above the ground
        V3    AB;          // to the lower end (centre of the chamber)
        float InvLengthSq; // 1 / |AB|^2
        V3    Middle;      // bounding sphere, for a quick reject
        float Bound;
    };

    // Game paths of a planet template (YLib::PlanetTemplate). Registry.cpp.
    struct TemplateInfo
    {
        const wchar_t* ClassPath;      // the blueprint class
        const wchar_t* VoxelComponent; // name of its UVoxelVolumeComponent
        const wchar_t* Biome;          // surface biome whose layers our biomes are copied from
        const wchar_t* PaletteEntry;   // palette entry copied for our colours (surface type, hardness)
        const wchar_t* CaveRegionKey;  // an underground biome name of the template (for the region-name table)
        double         CloudRadius;    // radius the stock cloud meshes were modelled for
    };
    const TemplateInfo* TemplateOf(PlanetTemplate T); // null if unknown

    const wchar_t* StockComponentName(StockPlanet Planet); // Stock.cpp
    std::wstring   ResolveAsset(const std::wstring& Name); // Catalog.cpp
    std::wstring   Sanitized(const std::wstring& Name);    // Registry.cpp: letters, digits, '_'

    struct PlanetRuntime;

    struct PlacementRuntime
    {
        const Placement* Def  = nullptr;
        uint32_t         Salt = 0; // makes every placement's patches different
    };

    struct BiomeRuntime
    {
        const Biome*         Def    = nullptr;
        PlanetRuntime*       Planet = nullptr;
        int                  Index  = 0;   // in the planet
        std::vector<int32_t> Palette;      // palette index per colour (sized at Start, filled by Builder)
        std::vector<int>     Placements;   // slots in the placement table
    };

    struct SkyState
    {
        AActor*               Clouds      = nullptr;
        AActor*               ProxyClouds = nullptr;
        std::vector<AActor*>  AuroraActors;
        std::vector<UObject*> AuroraMeshes;
        int                   LastVisible = -1;
    };

    struct PlanetRuntime
    {
        Planet*                    Def  = nullptr;
        const TemplateInfo*        Tpl  = nullptr;
        int                        Slot = 0;      // in the planet table
        std::vector<BiomeRuntime*> Biomes;
        std::vector<int32_t>       CavePalette;   // sized at Start
        int32_t                    FallbackPalette = 0; // template's palette entry (biomes without colours)
        std::vector<int>           CavePlacements;
        std::vector<Entrance>      Entrances;     // sized at Start, filled by Builder
        float                      BaseRadius    = 0.0f;
        float                      TopsoilRadius = 0.0f;

        // ---- this world (game thread only) ----
        UObject* Actor = nullptr;
        bool     Built = false;
        int      SyncTicks = 0;
        SkyState Sky;
    };

    struct StockRequest
    {
        StockPlanet  Planet;
        std::wstring Owner;     // mod folder name, sanitized (modifier names must be unique per mod)
        std::wstring Biome;
        Placement    What;
        int          Slot = -1; // placement table
    };

    struct PlanetDef
    {
        Planet       Def;
        std::wstring Owner; // mod folder name
    };

    // Definitions (filled through Api.cpp) and tables (filled by Start).
    extern std::deque<PlanetDef>    PlanetDefs;
    extern std::deque<StockRequest> StockRequests;

    extern PlanetRuntime    PlanetTable[MaxPlanets];
    extern int              NumPlanets;
    extern BiomeRuntime     BiomeTable[MaxBiomes];
    extern int              NumBiomes;
    extern PlacementRuntime PlacementTable[MaxPlacements];
    extern int              NumPlacements;

    bool BuildTables(); // Registry.cpp, called by Start()
    bool Start();       // Hook.cpp: build the tables and install the hook
    void Stop();
    void LoadPlanetMods(); // Api.cpp

    // ---- Generators.cpp: the functions the engine calls ------------------------------------------------------
    using DirectionFn = __m128 (*)(const __m128* X, const __m128* Y, const __m128* Z, const void* Ctx);
    using EntryFn     = void (*)(const __m128* PX, const __m128* PY, const __m128* PZ,
                                 const __m128* DX, const __m128* DY, const __m128* DZ, __m128* Out, const void* Ctx);

    DirectionFn BiomeWeightFn(int BiomeSlot);
    DirectionFn BiomeHeightFn(int BiomeSlot);
    EntryFn     BiomeEntryFn(int BiomeSlot);
    EntryFn     CaveEntryFn(int PlanetSlot);
    EntryFn     PlacementFn(int PlacementSlot);
    EntryFn     NothingFn();

    void  SetupEntrances(PlanetRuntime& P); // uses P.BaseRadius
    float GroundHeight(const PlanetRuntime& P, const Point& At);

    // ---- game-thread steps ----------------------------------------------------------------------------------
    void BuildPlanet(PlanetRuntime& P, UObject* Component);          // Builder.cpp
    void SpawnPlanets(const TemplateInfo* Template, UObject* TemplateComponent); // Spawner.cpp
    UObject* StockTemplateComponent(const TemplateInfo* Template); // Spawner.cpp, this world's
    void ForgetWorld();                                              // Spawner.cpp

    void SkyBeforeFinish(PlanetRuntime& P, UObject* Planet, UObject* WorldContext, Vector Where, double Scale); // Sky.cpp
    void SkyEnsureFog(UObject* Planet);
    void SkySync(PlanetRuntime& P);

    void ApplyStockPlacements(UObject* Component);                   // Stock.cpp

    void QueueRegionName(const std::wstring& Key, const wchar_t* TemplateKey, const std::wstring& Text); // RegionNames.cpp
    void RequeueRegionNames();   // a new world: check them again
    void RetryRegionNames();     // call now and then; cheap when nothing is pending
}
