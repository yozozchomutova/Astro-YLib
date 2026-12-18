/*
 * YLib/YLibApi.h - the binary interface between the Astro-YLib core and planet mods.
 *
 * Plain C, so it stays the same whatever compiler or settings a planet mod is built with. You normally
 * do not use it directly: YLib.hpp wraps it (YLib::AddPlanet, YLIB_PLANET_MOD, ...).
 *
 * How it works:
 *   - The core (ue4ss/Mods/AstroYLib/dlls/main.dll) is the only part that knows game addresses.
 *   - A planet mod is a plain DLL in ue4ss/Mods/<ModName>/ylib/. When Unreal is ready, the core loads it
 *     and calls its exported YLib_Register(api). The mod describes its planets through api->AddPlanet().
 *   - The core copies everything it is given. The only things it keeps pointing into the mod's DLL are
 *     the terrain functions, so the core never unloads a planet mod.
 *
 * Compatibility rules (for whoever changes this file):
 *   - Every struct starts with Size = sizeof(the struct the caller was built with). New fields are only
 *     ever appended; the core treats fields beyond Size as "not set".
 *   - Functions in YLibApi are only ever appended too.
 *   - YLIB_API_VERSION changes only when something must break; the core then refuses older mods with a
 *     clear log line instead of crashing.
 */
#ifndef YLIB_API_H
#define YLIB_API_H

#include <stdint.h>
#include <wchar.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Breaking version of this interface. */
#define YLIB_API_VERSION 1

/* Unset optional values in YLibSkyDesc are NaN (math.h NAN). */

/* ---- values ------------------------------------------------------------------------------------- */

/* Same layout as YLib::Point. Units: cm. */
typedef struct YLibPoint
{
    float X, Y, Z;    /* unit direction from the planet centre */
    float PX, PY, PZ; /* position relative to the centre (0 in weight / height functions) */
    int32_t Seed;     /* planet seed */
} YLibPoint;

typedef struct YLibColor { float R, G, B, A; } YLibColor;               /* linear 0..1; R = NaN means unset */
typedef struct YLibNamedColor { const wchar_t* Name; YLibColor Value; } YLibNamedColor;
typedef struct YLibCaveSample { float Distance; int32_t Color; } YLibCaveSample;

/* Terrain functions. They run on the engine's worker threads. */
typedef float          (*YLibFloatFn)(const YLibPoint* At); /* weight, height, density */
typedef int32_t        (*YLibIndexFn)(const YLibPoint* At); /* colour index */
typedef YLibCaveSample (*YLibCaveFn)(const YLibPoint* At);  /* cave shape */

/* ---- descriptions --------------------------------------------------------------------------------- */

typedef struct YLibPlacementDesc
{
    uint32_t Size;
    const wchar_t* Asset; /* "/Game/..." path, or a catalog name such as L"Plants/RoundReed" (Assets.hpp) */
    float PatchSize, Threshold, Density;
    YLibFloatFn Custom;   /* may be null */
} YLibPlacementDesc;

typedef struct YLibBiomeDesc
{
    uint32_t Size;
    const wchar_t* Name;
    const wchar_t* RegionName;
    YLibFloatFn Weight;    /* may be null */
    YLibFloatFn Height;    /* may be null */
    YLibIndexFn PickColor; /* may be null */
    const YLibNamedColor* Colors;
    uint32_t ColorCount;
    const YLibPlacementDesc* const* Placements;
    uint32_t PlacementCount;
} YLibBiomeDesc;

typedef struct YLibCaveDesc
{
    uint32_t Size;
    const wchar_t* Name;       /* null or empty = "<planet>_Caves" */
    const wchar_t* RegionName;
    YLibCaveFn Shape;          /* null = built-in caverns and tunnels */
    float CavernSize, CavernThreshold, TunnelSize, TunnelWidth;
    float RoofThickness, SolidCoreRadius;
    int32_t EntranceCount;
    float EntranceRadius, EntranceTop, EntranceDepth, EntranceSlope, ChamberRadius;
    const YLibNamedColor* Colors;
    uint32_t ColorCount;
    const YLibPlacementDesc* const* Placements;
    uint32_t PlacementCount;
} YLibCaveDesc;

typedef struct YLibAurora
{
    double Pitch, Yaw;
    YLibColor Primary, Secondary;
} YLibAurora;

typedef struct YLibSkyDesc
{
    uint32_t Size;
    /* colours: R = NaN means "keep the template's" */
    YLibColor DaytimeSkyColor, NightSkyColor;
    YLibColor FogColorCeiling, FogColorFloor, FogColorNightCeiling, FogColorNightFloor;
    YLibColor FogColorUnderground, FogSunHaloColor;
    /* NaN means "keep the template's" */
    float FogAtmosphereHeight, FogAtmosphereThickness, FogFalloff, FogMaxOpacity;
    float FogSunHaloIntensity, NightSkyIntensity;
    const wchar_t* Clouds;      /* catalog name or class path; null / empty = none */
    const wchar_t* ProxyClouds;
    YLibColor CloudColor;
    const wchar_t* AuroraClass;
    const YLibAurora* Auroras;
    uint32_t AuroraCount;
} YLibSkyDesc;

/* Planet templates (stock planets a new planet is copied from). */
#define YLIB_TEMPLATE_TERRAN 0

typedef struct YLibPlanetDesc
{
    uint32_t Size;
    const wchar_t* Name;
    int32_t Seed;
    int32_t Template; /* YLIB_TEMPLATE_* */
    float Radius, TopsoilDepth, WorldSize;
    double OrbitDistance, OrbitAngle;
    int32_t Slot;
    float LowestGround, HighestGround;
    const YLibBiomeDesc* const* Biomes;
    uint32_t BiomeCount;
    const YLibCaveDesc* Caves; /* may be null: defaults */
    const YLibSkyDesc* Sky;    /* may be null: the template's sky */
    const wchar_t* const* KeepGlobalActors;
    uint32_t KeepGlobalActorCount;
} YLibPlanetDesc;

/* Stock planets, for AddStockPlacement. */
enum
{
    YLIB_STOCK_SYLVA, YLIB_STOCK_DESOLO, YLIB_STOCK_CALIDOR, YLIB_STOCK_VESANIA,
    YLIB_STOCK_NOVUS, YLIB_STOCK_GLACIO, YLIB_STOCK_ATROX
};

/* Log levels */
enum { YLIB_LOG_INFO, YLIB_LOG_WARNING, YLIB_LOG_ERROR };

/* ---- what the core gives a planet mod ------------------------------------------------------------- */

typedef struct YLibApi
{
    uint32_t Size;
    uint32_t ApiVersion;        /* YLIB_API_VERSION of the core */
    const wchar_t* CoreVersion; /* e.g. L"0.2.0" */
    const wchar_t* ModName;     /* folder name of the mod being registered */

    /* 1 = accepted, 0 = refused (the reason is in the log). Only valid inside YLib_Register. */
    int32_t (*AddPlanet)(const YLibPlanetDesc* Planet);
    int32_t (*AddStockPlacement)(int32_t StockPlanet, const wchar_t* Biome, const YLibPlacementDesc* What);

    /* Writes "[YLib:<ModName>] Text" to the UE4SS log. Text should end with '\n'. */
    void (*Log)(int32_t Level, const wchar_t* Text);
} YLibApi;

/* Every planet mod DLL exports this. Return 1 on success. */
typedef int32_t (*YLibRegisterFn)(const YLibApi* Api);
#define YLIB_REGISTER_SYMBOL "YLib_Register"

#ifdef __cplusplus
}
#endif

#endif /* YLIB_API_H */
