/*
 * YLib/Stock.hpp - change the stock planets. EXPERIMENTAL: not yet tested in game.
 *
 *     // more laterite in Sylva's plains
 *     YLib::Stock::AddPlacement(YLib::StockPlanet::Sylva, L"Plains", YLib::Resources::Deposits(YLib::Resource::Laterite));
 *
 * Works the same way as the placements of a new planet (which are tested): a new placement modifier
 * is added to every layer of that biome, on the biome's first tick in each world. It only affects
 * terrain that is generated after that, which is all of it except what the save already changed.
 */
#pragma once

#include "Planet.hpp"

#include <string>

namespace YLib
{
    enum class StockPlanet
    {
        Sylva,   // Terran
        Desolo,  // TerranMoon
        Calidor, // Arid
        Vesania, // Exotic
        Novus,   // ExoticMoon
        Glacio,  // Tundra
        Atrox,   // Radiated
    };

    namespace Stock
    {
        // Name of the planet's UVoxelVolumeComponent ("TerranVoxels", "AridVoxels", ...).
        const wchar_t* ComponentName(StockPlanet Planet);

        // Adds a placement (resources, plants, rocks) to one biome of a stock planet. Call before Start().
        // BiomeName: a surface biome ("Plains", "Forests", "Mountains", "Crevasse" on Sylva) or an underground
        // one ("TerranCrust", ...). If the name is wrong, the log lists the names the planet has.
        void AddPlacement(StockPlanet Planet, const std::wstring& BiomeName, const Placement& What);
    }
}
