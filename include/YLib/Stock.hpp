/*
 * YLib/Stock.hpp - the stock planets, for changing them. EXPERIMENTAL: not yet tested in game.
 *
 *     // more laterite in Sylva's plains (inside your setup function)
 *     YLib::Stock::AddPlacement(YLib::StockPlanet::Sylva, L"Plains", YLib::Resources::Deposits(YLib::Resource::Laterite));
 *
 * Works the same way as the placements of a new planet (which are tested): a new placement modifier
 * is added to every layer of that biome, on the biome's first tick in each world. It only affects
 * terrain that is generated after that, which is all of it except what the save already changed.
 *
 * Stock::AddPlacement itself is in PlanetMod.hpp.
 */
#pragma once

#include <cstdint>

namespace YLib
{
    // Values match YLIB_STOCK_* in YLibApi.h.
    enum class StockPlanet : int32_t
    {
        Sylva,   // Terran
        Desolo,  // TerranMoon
        Calidor, // Arid
        Vesania, // Exotic
        Novus,   // ExoticMoon
        Glacio,  // Tundra
        Atrox,   // Radiated
    };
}
