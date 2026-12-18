/*
 * YLib/Assets.hpp - paths of stock game assets that are known to work with the library.
 *
 * Placements only work with assets the game has already loaded. Everything listed here is used by a
 * stock planet, so it is loaded once a save is running. You can use any other "/Game/....ObjPl_X.ObjPl_X"
 * path as well; if it is not loaded, the library logs "NOT LOADED, skipped" and leaves it out.
 *
 * Tip: FModel (or UAssetGUI) on pakchunk0 shows every ObjPl_* asset under /Game/Planets/.
 */
#pragma once

#include "Planet.hpp"

#include <string>
#include <vector>

#define YLIB_TM L"/Game/Planets/TerrainModifiers/"

namespace YLib::Assets
{
    namespace Plants
    {
        inline constexpr const wchar_t* Rods          = YLIB_TM L"General/Plants/ObjPl_Rods_01.ObjPl_Rods_01";
        inline constexpr const wchar_t* RoundReed     = YLIB_TM L"General/Plants/ObjPl_RoundReed_01.ObjPl_RoundReed_01";
        inline constexpr const wchar_t* ExoticNettle  = YLIB_TM L"Exotic/ObjectPlacements/Plants/ObjPl_Exotic_Nettle.ObjPl_Exotic_Nettle";
        inline constexpr const wchar_t* ExoticGrass   = YLIB_TM L"Exotic/ObjectPlacements/Plants/ObjPl_Exotic_Grass.ObjPl_Exotic_Grass";
        inline constexpr const wchar_t* RoundFlower   = YLIB_TM L"Exotic/ObjectPlacements/Plants/ObjPl_Plant055_RoundFlower.ObjPl_Plant055_RoundFlower";
        inline constexpr const wchar_t* BannerLeaf    = YLIB_TM L"Exotic/ObjectPlacements/Plants/ObjPl_Exotic_BannerLeaf.ObjPl_Exotic_BannerLeaf";
        inline constexpr const wchar_t* HangingPlant  = YLIB_TM L"Exotic/ObjectPlacements/Plants/ObjPl_Exotic_Plant058.ObjPl_Exotic_Plant058"; // hangs from cave ceilings
        inline constexpr const wchar_t* FeatherLeaf   = YLIB_TM L"ExoticMoon/ObjectPlacements/Plants/ObjPl_Flats_FeatherLeaf.ObjPl_Flats_FeatherLeaf";
        inline constexpr const wchar_t* TallRoundTree = YLIB_TM L"ExoticMoon/ObjectPlacements/Plants/ObjPl_Tall_RoundTree042_01c.ObjPl_Tall_RoundTree042_01c";
        inline constexpr const wchar_t* FungusTree    = YLIB_TM L"Terran/ObjectPlacements/Plants/ObjPl_045_RoundFungusTree_01b.ObjPl_045_RoundFungusTree_01b";
        inline constexpr const wchar_t* SharpTree     = YLIB_TM L"Terran/ObjectPlacements/Plants/ObjPl_Tall_046_SharpTree_01.ObjPl_Tall_046_SharpTree_01";
        inline constexpr const wchar_t* GroundFungus  = YLIB_TM L"Terran/ObjectPlacements/Plants/ObjPl_RoundFungus_Ground_01.ObjPl_RoundFungus_Ground_01";
        inline constexpr const wchar_t* TundraTree    = YLIB_TM L"Tundra/ObjectPlacements/Plants/ObjPl_OrganicPOI_Tundra_Plant011_SharpTree.ObjPl_OrganicPOI_Tundra_Plant011_SharpTree";
        inline constexpr const wchar_t* TundraGrass   = YLIB_TM L"Tundra/ObjectPlacements/Plants/ObjPl_Tundra_Grass_SharpTall.ObjPl_Tundra_Grass_SharpTall";
        inline constexpr const wchar_t* TundraFlower  = YLIB_TM L"Tundra/ObjectPlacements/Plants/ObjPl_Tundra_Plant019_SharpFlower.ObjPl_Tundra_Plant019_SharpFlower";
    }

    namespace Rocks
    {
        inline constexpr const wchar_t* BubbleSpire   = YLIB_TM L"General/Rocks/ObjPl_Rock_BubbleSpire_01.ObjPl_Rock_BubbleSpire_01";
        inline constexpr const wchar_t* Stalactite_A  = YLIB_TM L"General/Rocks/ObjPl_Caverns_Stalactite_01a.ObjPl_Caverns_Stalactite_01a"; // cave ceilings
        inline constexpr const wchar_t* Stalactite_E  = YLIB_TM L"General/Rocks/ObjPl_Caverns_Stalactite_01e.ObjPl_Caverns_Stalactite_01e"; // cave ceilings
        inline constexpr const wchar_t* Stalagmite_A  = YLIB_TM L"General/Rocks/ObjPl_Caverns_Stalagmite_01a.ObjPl_Caverns_Stalagmite_01a";
        inline constexpr const wchar_t* CaveCubes     = YLIB_TM L"General/Rocks/ObjPl_Caverns_Cubes_01.ObjPl_Caverns_Cubes_01";
        inline constexpr const wchar_t* TundraPyramid = YLIB_TM L"Tundra/ObjectPlacements/Rocks/ObjPl_Tundra_PyramidRock_Lite.ObjPl_Tundra_PyramidRock_Lite";
        inline constexpr const wchar_t* TundraRockBud = YLIB_TM L"Tundra/ObjectPlacements/Rocks/ObjPl_Tundra_RockBud.ObjPl_Tundra_RockBud";
    }

    namespace Effects
    {
        inline constexpr const wchar_t* SnowBillows = YLIB_TM L"EnvironmentEffects/ObjPl_Tundra_Billows.ObjPl_Tundra_Billows"; // drifting snow

        // NOT recommended: ObjPl_Flats_Geysers_01. Being launched by a geyser crashed the game on a
        // spawned planet (stock bug in UAstroPlayMontageTask, see docs/HowItWorks.md).
    }

    // Cloud and aurora blueprints. Only the Exotic ones are tested on a spawned planet.
    namespace Clouds
    {
        inline constexpr const wchar_t* Exotic       = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Exotic.BP_Clouds_Mesh_Exotic_C";
        inline constexpr const wchar_t* ExoticProxy  = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Exotic_Proxy.BP_Clouds_Mesh_Exotic_Proxy_C";
        inline constexpr const wchar_t* Terran       = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Terran.BP_Clouds_Mesh_Terran_C";
        inline constexpr const wchar_t* TerranProxy  = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Terran_Proxy.BP_Clouds_Mesh_Terran_Proxy_C";
        inline constexpr const wchar_t* Arid         = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Arid.BP_Clouds_Mesh_Arid_C";
        inline constexpr const wchar_t* AridProxy    = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Arid_Proxy.BP_Clouds_Mesh_Arid_Proxy_C";
        inline constexpr const wchar_t* Tundra       = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Tundra.BP_Clouds_Mesh_Tundra_C";
        inline constexpr const wchar_t* TundraProxy  = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Tundra_Proxy.BP_Clouds_Mesh_Tundra_Proxy_C";
        inline constexpr const wchar_t* Radiated     = L"/Game/Planets/Clouds/BP_Clouds_Mesh_Radiated.BP_Clouds_Mesh_Radiated_C";
        inline constexpr const wchar_t* RadiatedProxy= L"/Game/Planets/Clouds/BP_Clouds_Mesh_Radiated_Proxy.BP_Clouds_Mesh_Radiated_Proxy_C";

        inline constexpr const wchar_t* AuroraExotic = L"/Game/Planets/Clouds/BP_Atmos_Mesh_Exotic.BP_Atmos_Mesh_Exotic_C";
    }
}

#undef YLIB_TM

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
        // "/Game/Planets/Resources/Grouped/ObjPl_<Name>.ObjPl_<Name>"
        std::wstring Path(Resource What);
        const wchar_t* Name(Resource What);

        // All resources in an order that depends only on Seed. Deal them out to your biomes to give
        // every planet seed a different mix: Shuffled(P.Seed)[0], [1], ...
        std::vector<Resource> Shuffled(int32_t Seed);

        // Deposits in rare patches. Defaults: patches of ~40 m on about 2 % of the ground, a few deposits each.
        Placement Deposits(Resource What, float PatchSize = 4000.0f, float Threshold = 0.86f, float Density = 0.14f);
    }
}
