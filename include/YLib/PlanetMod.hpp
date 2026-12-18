/*
 * YLib/PlanetMod.hpp - make a planet mod: a small DLL that the Astro-YLib core loads.
 *
 *     #include <YLib/YLib.hpp>
 *
 *     static void Setup()
 *     {
 *         YLib::Planet& P = YLib::AddPlanet(L"Mine");
 *         ...
 *     }
 *     YLIB_PLANET_MOD(Setup)
 *
 * Install the DLL as ue4ss/Mods/<YourMod>/ylib/<YourMod>.dll, next to the core in ue4ss/Mods/AstroYLib/.
 * Setup() runs once, when Unreal is ready. The mod does not link UE4SS or the core: everything goes
 * through the C interface in YLibApi.h, so it keeps working when the core is updated.
 */
#pragma once

#include "YLibApi.h"
#include "Planet.hpp"
#include "Stock.hpp"

#include <cmath>
#include <cstddef>
#include <deque>
#include <exception>
#include <limits>
#include <optional>
#include <string>
#include <vector>

namespace YLib
{
    // Things a planet mod registers. They are only read by YLIB_PLANET_MOD after Setup() returns.
    namespace Detail
    {
        struct StockEntry
        {
            StockPlanet  Planet;
            std::wstring Biome;
            Placement    What;
        };

        inline std::deque<Planet>& Planets() { static std::deque<Planet> Value; return Value; }
        inline std::vector<StockEntry>& StockEntries() { static std::vector<StockEntry> Value; return Value; }
        inline const YLibApi*& Api() { static const YLibApi* Value = nullptr; return Value; }
    }

    // Registers a new planet. Call it in your setup function. The reference stays valid.
    inline Planet& AddPlanet(const std::wstring& Name)
    {
        Planet& P = Detail::Planets().emplace_back();
        P.Name = Name;
        return P;
    }

    namespace Stock
    {
        // Adds a placement (resources, plants, rocks) to one biome of a stock planet. EXPERIMENTAL.
        // BiomeName: a surface biome ("Plains", "Forests", "Mountains", "Crevasse" on Sylva) or an underground
        // one ("TerranCrust", ...). If the name is wrong, the log lists the names the planet has.
        inline void AddPlacement(StockPlanet Planet, const std::wstring& BiomeName, const Placement& What)
        {
            Detail::StockEntries().push_back({Planet, BiomeName, What});
        }
    }

    // Writes a line to the UE4SS log, prefixed with "[YLib:<YourMod>] ". Only works inside Setup().
    inline void Log(const std::wstring& Text)
    {
        if (const YLibApi* A = Detail::Api()) A->Log(YLIB_LOG_INFO, (Text + L"\n").c_str());
    }

    namespace Detail
    {
        // The C++ types must match the C ones exactly: terrain functions are passed through unchanged.
        static_assert(sizeof(Point) == sizeof(YLibPoint) && offsetof(Point, Seed) == offsetof(YLibPoint, Seed), "Point layout");
        static_assert(sizeof(LinearColor) == sizeof(YLibColor), "LinearColor layout");
        static_assert(sizeof(CaveSample) == sizeof(YLibCaveSample) && offsetof(CaveSample, Color) == offsetof(YLibCaveSample, Color), "CaveSample layout");

        // A `const Point&` parameter is passed as a pointer, so these are the same functions in C terms.
        inline YLibFloatFn ToC(float (*F)(const Point&)) { return reinterpret_cast<YLibFloatFn>(F); }
        inline YLibIndexFn ToC(int (*F)(const Point&)) { return reinterpret_cast<YLibIndexFn>(F); }
        inline YLibCaveFn  ToC(CaveSample (*F)(const Point&)) { return reinterpret_cast<YLibCaveFn>(F); }

        inline YLibColor ToC(const LinearColor& C) { return {C.R, C.G, C.B, C.A}; }
        inline YLibColor ToC(const std::optional<LinearColor>& C)
        {
            const float Unset = std::numeric_limits<float>::quiet_NaN();
            return C ? ToC(*C) : YLibColor{Unset, Unset, Unset, Unset};
        }
        inline float ToC(const std::optional<float>& V) { return V ? *V : std::numeric_limits<float>::quiet_NaN(); }

        // Owns the C structs for one AddPlanet call. deque: element addresses stay valid while it grows.
        struct DescBuilder
        {
            std::deque<YLibPlacementDesc>                    PlacementDescs;
            std::deque<std::vector<const YLibPlacementDesc*>> PlacementLists;
            std::deque<std::vector<YLibNamedColor>>          ColorLists;
            std::deque<YLibBiomeDesc>                        BiomeDescs;
            std::vector<const YLibBiomeDesc*>                BiomeList;
            std::vector<YLibAurora>                          Auroras;
            std::vector<const wchar_t*>                      KeepList;
            YLibCaveDesc   Cave{};
            YLibSkyDesc    Sky{};
            YLibPlanetDesc Planet{};

            const YLibPlacementDesc* Add(const Placement& P)
            {
                YLibPlacementDesc& D = PlacementDescs.emplace_back();
                D = {sizeof(YLibPlacementDesc), P.Asset.c_str(), P.PatchSize, P.Threshold, P.Density, ToC(P.Custom)};
                return &D;
            }

            const std::vector<const YLibPlacementDesc*>& List(const std::vector<Placement>& Ps)
            {
                std::vector<const YLibPlacementDesc*>& L = PlacementLists.emplace_back();
                for (const Placement& P : Ps) L.push_back(Add(P));
                return L;
            }

            const std::vector<YLibNamedColor>& List(const std::vector<NamedColor>& Cs)
            {
                std::vector<YLibNamedColor>& L = ColorLists.emplace_back();
                for (const NamedColor& C : Cs) L.push_back({C.Name.c_str(), ToC(C.Value)});
                return L;
            }

            const YLibPlanetDesc* Build(const YLib::Planet& P)
            {
                for (const Biome& B : P.Biomes)
                {
                    const auto& Colors = List(B.Colors);
                    const auto& Places = List(B.Placements);
                    YLibBiomeDesc& D = BiomeDescs.emplace_back();
                    D = {sizeof(YLibBiomeDesc), B.Name.c_str(), B.RegionName.c_str(),
                         ToC(B.Weight), ToC(B.Height), ToC(B.PickColor),
                         Colors.data(), static_cast<uint32_t>(Colors.size()),
                         Places.data(), static_cast<uint32_t>(Places.size())};
                    BiomeList.push_back(&D);
                }

                const CaveSettings& C = P.Caves;
                const auto& CaveColors = List(C.Colors);
                const auto& CavePlaces = List(C.Placements);
                Cave = {sizeof(YLibCaveDesc), C.Name.c_str(), C.RegionName.c_str(), ToC(C.Shape),
                        C.CavernSize, C.CavernThreshold, C.TunnelSize, C.TunnelWidth,
                        C.RoofThickness, C.SolidCoreRadius,
                        C.EntranceCount, C.EntranceRadius, C.EntranceTop, C.EntranceDepth, C.EntranceSlope, C.ChamberRadius,
                        CaveColors.data(), static_cast<uint32_t>(CaveColors.size()),
                        CavePlaces.data(), static_cast<uint32_t>(CavePlaces.size())};

                const SkySettings& S = P.Sky;
                for (const Aurora& A : S.Auroras) Auroras.push_back({A.Pitch, A.Yaw, ToC(A.Primary), ToC(A.Secondary)});
                Sky = {sizeof(YLibSkyDesc),
                       ToC(S.DaytimeSkyColor), ToC(S.NightSkyColor),
                       ToC(S.FogColorCeiling), ToC(S.FogColorFloor), ToC(S.FogColorNightCeiling), ToC(S.FogColorNightFloor),
                       ToC(S.FogColorUnderground), ToC(S.FogSunHaloColor),
                       ToC(S.FogAtmosphereHeight), ToC(S.FogAtmosphereThickness), ToC(S.FogFalloff), ToC(S.FogMaxOpacity),
                       ToC(S.FogSunHaloIntensity), ToC(S.NightSkyIntensity),
                       S.Clouds.c_str(), S.ProxyClouds.c_str(), ToC(S.CloudColor),
                       S.AuroraClass.c_str(), Auroras.data(), static_cast<uint32_t>(Auroras.size())};

                for (const std::wstring& K : P.KeepGlobalActors) KeepList.push_back(K.c_str());

                Planet = {sizeof(YLibPlanetDesc), P.Name.c_str(), P.Seed, static_cast<int32_t>(P.Template),
                          P.Radius, P.TopsoilDepth, P.WorldSize, P.OrbitDistance, P.OrbitAngle, P.Slot,
                          P.LowestGround, P.HighestGround,
                          BiomeList.data(), static_cast<uint32_t>(BiomeList.size()),
                          &Cave, &Sky, KeepList.data(), static_cast<uint32_t>(KeepList.size())};
                return &Planet;
            }
        };

        // What YLIB_PLANET_MOD's exported YLib_Register does.
        inline int32_t Register(const YLibApi* A, void (*Setup)())
        {
            if (!A || A->Size < offsetof(YLibApi, Log) + sizeof(A->Log)) return 0;
            if (A->ApiVersion != YLIB_API_VERSION)
            {
                A->Log(YLIB_LOG_ERROR, (L"this mod was built for YLib interface " + std::to_wstring(YLIB_API_VERSION) +
                                        L", the installed core has " + std::to_wstring(A->ApiVersion) +
                                        L". Install a matching Astro-YLib core.\n").c_str());
                return 0;
            }
            Api() = A;
            try
            {
                Setup();
            }
            catch (const std::exception&)
            {
                A->Log(YLIB_LOG_ERROR, L"setup threw an exception, mod skipped\n");
                Api() = nullptr;
                return 0;
            }

            int32_t Ok = 1;
            for (const YLib::Planet& P : Planets())
            {
                DescBuilder B;
                Ok &= A->AddPlanet(B.Build(P));
            }
            for (const StockEntry& E : StockEntries())
            {
                DescBuilder B;
                Ok &= A->AddStockPlacement(static_cast<int32_t>(E.Planet), E.Biome.c_str(), B.Add(E.What));
            }
            Api() = nullptr;
            return Ok;
        }
    }
}

// Exports YLib_Register, which the core calls once with its interface. SetupFunction: void Setup().
#define YLIB_PLANET_MOD(SetupFunction)                                                             \
    extern "C" __declspec(dllexport) int32_t YLib_Register(const YLibApi* Api)                    \
    {                                                                                              \
        return YLib::Detail::Register(Api, &SetupFunction);                                        \
    }
