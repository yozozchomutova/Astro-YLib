/*
 * YLib/Assets.hpp - names of stock game assets that are known to work with the library.
 *
 * These are CATALOG NAMES ("Plants/RoundReed"), not game paths: the core turns them into
 * "/Game/..." paths. When a game update moves an asset, only the core needs a fix, and every mod that
 * uses the name keeps working. A full "/Game/..." path works too but is not fixed for you.
 *
 * Placements only work with assets the game has already loaded. Everything listed here is used by a
 * stock planet, so it is loaded once a save is running. You can use any other "/Game/....ObjPl_X.ObjPl_X"
 * path as well; if it is not loaded, the library logs "NOT LOADED, skipped" and leaves it out.
 *
 * Tip: FModel (or UAssetGUI) on pakchunk0 shows every ObjPl_* asset under /Game/Planets/.
 */
#pragma once

#include "Planet.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace YLib::Assets
{
    namespace Plants
    {
        inline constexpr const wchar_t* Rods          = L"Plants/Rods";
        inline constexpr const wchar_t* RoundReed     = L"Plants/RoundReed";
        inline constexpr const wchar_t* ExoticNettle  = L"Plants/ExoticNettle";
        inline constexpr const wchar_t* ExoticGrass   = L"Plants/ExoticGrass";
        inline constexpr const wchar_t* RoundFlower   = L"Plants/RoundFlower";
        inline constexpr const wchar_t* BannerLeaf    = L"Plants/BannerLeaf";
        inline constexpr const wchar_t* HangingPlant  = L"Plants/HangingPlant"; // hangs from cave ceilings
        inline constexpr const wchar_t* FeatherLeaf   = L"Plants/FeatherLeaf";
        inline constexpr const wchar_t* TallRoundTree = L"Plants/TallRoundTree";
        inline constexpr const wchar_t* FungusTree    = L"Plants/FungusTree";
        inline constexpr const wchar_t* SharpTree     = L"Plants/SharpTree";
        inline constexpr const wchar_t* GroundFungus  = L"Plants/GroundFungus";
        inline constexpr const wchar_t* TundraTree    = L"Plants/TundraTree";
        inline constexpr const wchar_t* TundraGrass   = L"Plants/TundraGrass";
        inline constexpr const wchar_t* TundraFlower  = L"Plants/TundraFlower";
    }

    namespace Rocks
    {
        inline constexpr const wchar_t* BubbleSpire   = L"Rocks/BubbleSpire";
        inline constexpr const wchar_t* Stalactite_A  = L"Rocks/Stalactite_A"; // cave ceilings
        inline constexpr const wchar_t* Stalactite_E  = L"Rocks/Stalactite_E"; // cave ceilings
        inline constexpr const wchar_t* Stalagmite_A  = L"Rocks/Stalagmite_A";
        inline constexpr const wchar_t* CaveCubes     = L"Rocks/CaveCubes";
        inline constexpr const wchar_t* TundraPyramid = L"Rocks/TundraPyramid";
        inline constexpr const wchar_t* TundraRockBud = L"Rocks/TundraRockBud";
    }

    namespace Effects
    {
        inline constexpr const wchar_t* SnowBillows = L"Effects/SnowBillows"; // drifting snow

        // NOT recommended: ObjPl_Flats_Geysers_01. Being launched by a geyser crashed the game on a
        // spawned planet (stock bug in UAstroPlayMontageTask, see docs/HowItWorks.md).
    }

    // Cloud and aurora blueprints. Only the Exotic ones are tested on a spawned planet.
    namespace Clouds
    {
        inline constexpr const wchar_t* Exotic       = L"Clouds/Exotic";
        inline constexpr const wchar_t* ExoticProxy  = L"Clouds/ExoticProxy";
        inline constexpr const wchar_t* Terran       = L"Clouds/Terran";
        inline constexpr const wchar_t* TerranProxy  = L"Clouds/TerranProxy";
        inline constexpr const wchar_t* Arid         = L"Clouds/Arid";
        inline constexpr const wchar_t* AridProxy    = L"Clouds/AridProxy";
        inline constexpr const wchar_t* Tundra       = L"Clouds/Tundra";
        inline constexpr const wchar_t* TundraProxy  = L"Clouds/TundraProxy";
        inline constexpr const wchar_t* Radiated     = L"Clouds/Radiated";
        inline constexpr const wchar_t* RadiatedProxy= L"Clouds/RadiatedProxy";

        inline constexpr const wchar_t* AuroraExotic = L"Clouds/AuroraExotic";
    }
}

namespace YLib
{
    // Resources that spawn as surface deposits (the "Grouped" object placements).
    enum class Resource
    {
        Compound, Resin, Clay, Quartz, Graphite, Ammonium, Laterite,
        Malachite, Sphalerite, Wolframite, Titanite, Lithium, Hematite, Astronium,
        Count
    };

    namespace Resources
    {
        inline const wchar_t* Name(Resource What)
        {
            static const wchar_t* const Names[] = {
                L"Compound", L"Resin", L"Clay", L"Quartz", L"Graphite", L"Ammonium", L"Laterite",
                L"Malachite", L"Sphalerite", L"Wolframite", L"Titanite", L"Lithium", L"Hematite", L"Astronium",
            };
            static_assert(sizeof(Names) / sizeof(Names[0]) == static_cast<size_t>(Resource::Count), "one name per resource");
            const auto i = static_cast<size_t>(What);
            return i < static_cast<size_t>(Resource::Count) ? Names[i] : L"";
        }

        // Catalog name of the resource's deposits: "Resources/<Name>"
        // (the core turns it into /Game/Planets/Resources/Grouped/ObjPl_<Name>.ObjPl_<Name>).
        inline std::wstring Path(Resource What) { return std::wstring(L"Resources/") + Name(What); }

        // All resources in an order that depends only on Seed. Deal them out to your biomes to give
        // every planet seed a different mix: Shuffled(P.Seed)[0], [1], ...
        inline std::vector<Resource> Shuffled(int32_t Seed)
        {
            std::vector<Resource> Pool;
            for (int i = 0; i < static_cast<int>(Resource::Count); ++i) Pool.push_back(static_cast<Resource>(i));
            uint32_t S = static_cast<uint32_t>(Seed) * 0x9E3779B1u | 1u; // xorshift
            for (int i = static_cast<int>(Pool.size()) - 1; i > 0; --i)
            {
                S ^= S << 13; S ^= S >> 17; S ^= S << 5;
                std::swap(Pool[i], Pool[S % static_cast<uint32_t>(i + 1)]);
            }
            return Pool;
        }

        // Deposits in rare patches. Defaults: patches of ~40 m on about 2 % of the ground, a few deposits each.
        inline Placement Deposits(Resource What, float PatchSize = 4000.0f, float Threshold = 0.86f, float Density = 0.14f)
        {
            return Placement{Path(What), PatchSize, Threshold, Density};
        }
    }
}
