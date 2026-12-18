/*
 * Catalog.cpp - catalog names (YLib/Assets.hpp) -> game paths.
 *
 * This table is the reason planet mods use names instead of paths: when a game update moves an
 * asset, fix the path here and release the core; every planet mod keeps working.
 */
#include "Internal.hpp"

#include <YLib/Assets.hpp>

namespace YLib::Internal
{
    struct CatalogEntry { const wchar_t* Name; const wchar_t* Path; };

    static const CatalogEntry Catalog[] = {
        {L"Plants/Rods", L"/Game/Planets/TerrainModifiers/General/Plants/ObjPl_Rods_01.ObjPl_Rods_01"},
        {L"Plants/RoundReed", L"/Game/Planets/TerrainModifiers/General/Plants/ObjPl_RoundReed_01.ObjPl_RoundReed_01"},
        {L"Plants/ExoticNettle", L"/Game/Planets/TerrainModifiers/Exotic/ObjectPlacements/Plants/ObjPl_Exotic_Nettle.ObjPl_Exotic_Nettle"},
        {L"Plants/ExoticGrass", L"/Game/Planets/TerrainModifiers/Exotic/ObjectPlacements/Plants/ObjPl_Exotic_Grass.ObjPl_Exotic_Grass"},
        {L"Plants/RoundFlower", L"/Game/Planets/TerrainModifiers/Exotic/ObjectPlacements/Plants/ObjPl_Plant055_RoundFlower.ObjPl_Plant055_RoundFlower"},
        {L"Plants/BannerLeaf", L"/Game/Planets/TerrainModifiers/Exotic/ObjectPlacements/Plants/ObjPl_Exotic_BannerLeaf.ObjPl_Exotic_BannerLeaf"},
        {L"Plants/HangingPlant", L"/Game/Planets/TerrainModifiers/Exotic/ObjectPlacements/Plants/ObjPl_Exotic_Plant058.ObjPl_Exotic_Plant058"},
        {L"Plants/FeatherLeaf", L"/Game/Planets/TerrainModifiers/ExoticMoon/ObjectPlacements/Plants/ObjPl_Flats_FeatherLeaf.ObjPl_Flats_FeatherLeaf"},
        {L"Plants/TallRoundTree", L"/Game/Planets/TerrainModifiers/ExoticMoon/ObjectPlacements/Plants/ObjPl_Tall_RoundTree042_01c.ObjPl_Tall_RoundTree042_01c"},
        {L"Plants/FungusTree", L"/Game/Planets/TerrainModifiers/Terran/ObjectPlacements/Plants/ObjPl_045_RoundFungusTree_01b.ObjPl_045_RoundFungusTree_01b"},
        {L"Plants/SharpTree", L"/Game/Planets/TerrainModifiers/Terran/ObjectPlacements/Plants/ObjPl_Tall_046_SharpTree_01.ObjPl_Tall_046_SharpTree_01"},
        {L"Plants/GroundFungus", L"/Game/Planets/TerrainModifiers/Terran/ObjectPlacements/Plants/ObjPl_RoundFungus_Ground_01.ObjPl_RoundFungus_Ground_01"},
        {L"Plants/TundraTree", L"/Game/Planets/TerrainModifiers/Tundra/ObjectPlacements/Plants/ObjPl_OrganicPOI_Tundra_Plant011_SharpTree.ObjPl_OrganicPOI_Tundra_Plant011_SharpTree"},
        {L"Plants/TundraGrass", L"/Game/Planets/TerrainModifiers/Tundra/ObjectPlacements/Plants/ObjPl_Tundra_Grass_SharpTall.ObjPl_Tundra_Grass_SharpTall"},
        {L"Plants/TundraFlower", L"/Game/Planets/TerrainModifiers/Tundra/ObjectPlacements/Plants/ObjPl_Tundra_Plant019_SharpFlower.ObjPl_Tundra_Plant019_SharpFlower"},
        {L"Rocks/BubbleSpire", L"/Game/Planets/TerrainModifiers/General/Rocks/ObjPl_Rock_BubbleSpire_01.ObjPl_Rock_BubbleSpire_01"},
        {L"Rocks/Stalactite_A", L"/Game/Planets/TerrainModifiers/General/Rocks/ObjPl_Caverns_Stalactite_01a.ObjPl_Caverns_Stalactite_01a"},
        {L"Rocks/Stalactite_E", L"/Game/Planets/TerrainModifiers/General/Rocks/ObjPl_Caverns_Stalactite_01e.ObjPl_Caverns_Stalactite_01e"},
        {L"Rocks/Stalagmite_A", L"/Game/Planets/TerrainModifiers/General/Rocks/ObjPl_Caverns_Stalagmite_01a.ObjPl_Caverns_Stalagmite_01a"},
        {L"Rocks/CaveCubes", L"/Game/Planets/TerrainModifiers/General/Rocks/ObjPl_Caverns_Cubes_01.ObjPl_Caverns_Cubes_01"},
        {L"Rocks/TundraPyramid", L"/Game/Planets/TerrainModifiers/Tundra/ObjectPlacements/Rocks/ObjPl_Tundra_PyramidRock_Lite.ObjPl_Tundra_PyramidRock_Lite"},
        {L"Rocks/TundraRockBud", L"/Game/Planets/TerrainModifiers/Tundra/ObjectPlacements/Rocks/ObjPl_Tundra_RockBud.ObjPl_Tundra_RockBud"},
        {L"Effects/SnowBillows", L"/Game/Planets/TerrainModifiers/EnvironmentEffects/ObjPl_Tundra_Billows.ObjPl_Tundra_Billows"},
        {L"Clouds/Exotic", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Exotic.BP_Clouds_Mesh_Exotic_C"},
        {L"Clouds/ExoticProxy", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Exotic_Proxy.BP_Clouds_Mesh_Exotic_Proxy_C"},
        {L"Clouds/Terran", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Terran.BP_Clouds_Mesh_Terran_C"},
        {L"Clouds/TerranProxy", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Terran_Proxy.BP_Clouds_Mesh_Terran_Proxy_C"},
        {L"Clouds/Arid", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Arid.BP_Clouds_Mesh_Arid_C"},
        {L"Clouds/AridProxy", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Arid_Proxy.BP_Clouds_Mesh_Arid_Proxy_C"},
        {L"Clouds/Tundra", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Tundra.BP_Clouds_Mesh_Tundra_C"},
        {L"Clouds/TundraProxy", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Tundra_Proxy.BP_Clouds_Mesh_Tundra_Proxy_C"},
        {L"Clouds/Radiated", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Radiated.BP_Clouds_Mesh_Radiated_C"},
        {L"Clouds/RadiatedProxy", L"/Game/Planets/Clouds/BP_Clouds_Mesh_Radiated_Proxy.BP_Clouds_Mesh_Radiated_Proxy_C"},
        {L"Clouds/AuroraExotic", L"/Game/Planets/Clouds/BP_Atmos_Mesh_Exotic.BP_Atmos_Mesh_Exotic_C"},
    };

    std::wstring ResolveAsset(const std::wstring& Name)
    {
        if (Name.empty() || Name[0] == L'/') return Name; // already a game path

        constexpr wchar_t ResourcePrefix[] = L"Resources/";
        if (Name.rfind(ResourcePrefix, 0) == 0)
        {
            const std::wstring Short = Name.substr(std::size(ResourcePrefix) - 1);
            for (int i = 0; i < static_cast<int>(Resource::Count); ++i)
            {
                if (Short == Resources::Name(static_cast<Resource>(i)))
                {
                    const std::wstring N = L"ObjPl_" + Short;
                    return L"/Game/Planets/Resources/Grouped/" + N + L"." + N;
                }
            }
        }
        for (const CatalogEntry& E : Catalog)
        {
            if (Name == E.Name) return E.Path;
        }
        Warn(L"unknown asset name '{}' (not in this core's catalog; a newer core may know it)\n", Name);
        return Name;
    }
}
