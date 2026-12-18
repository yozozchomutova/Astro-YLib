/*
 * Registry.cpp - the definitions a mod fills in, and how Start() turns them into runtime tables.
 */
#include "Internal.hpp"

#include <YLib/Assets.hpp>

#include <algorithm>
#include <cwctype>
#include <iterator>
#include <utility>

namespace YLib
{
    // ---- templates ------------------------------------------------------------------------------------------
    const PlanetTemplate Templates::Terran{
        L"/Game/Planets/PlanetAssets/T2_Planet_Terran.T2_Planet_Terran_C",
        L"TerranVoxels",
        L"Plains",
        L"Plains 2",      // grass surface type, no custom material
        L"TerranCrust",
        120000.0,
    };

    // ---- definitions -------------------------------------------------------------------------------------------
    Planet& AddPlanet(const std::wstring& Name)
    {
        Planet& P = Internal::PlanetDefs.emplace_back();
        P.Name = Name;
        return P;
    }

    Biome& Planet::AddBiome(const std::wstring& BiomeName, const std::wstring& RegionName)
    {
        Biome& B = Biomes.emplace_back();
        B.Name       = BiomeName;
        B.RegionName = RegionName;
        return B;
    }

    Biome& Biome::AddColor(const std::wstring& ColorName, LinearColor Value)
    {
        Colors.push_back({ColorName, Value});
        return *this;
    }

    Biome& Biome::Add(const Placement& What)
    {
        Placements.push_back(What);
        return *this;
    }

    CaveSettings& CaveSettings::AddColor(const std::wstring& ColorName, LinearColor Value)
    {
        Colors.push_back({ColorName, Value});
        return *this;
    }

    CaveSettings& CaveSettings::Add(const Placement& What)
    {
        Placements.push_back(What);
        return *this;
    }

    // ---- resources -----------------------------------------------------------------------------------------------
    static const wchar_t* const ResourceNames[] = {
        L"Compound", L"Resin", L"Clay", L"Quartz", L"Graphite", L"Ammonium", L"Laterite",
        L"Malachite", L"Sphalerite", L"Wolframite", L"Titanite", L"Lithium", L"Hematite", L"Astronium",
    };
    static_assert(std::size(ResourceNames) == static_cast<size_t>(Resource::Count), "one name per resource");

    const wchar_t* Resources::Name(Resource What)
    {
        const auto i = static_cast<size_t>(What);
        return i < std::size(ResourceNames) ? ResourceNames[i] : L"";
    }

    std::wstring Resources::Path(Resource What)
    {
        const std::wstring N = std::wstring(L"ObjPl_") + Name(What);
        return L"/Game/Planets/Resources/Grouped/" + N + L"." + N;
    }

    std::vector<Resource> Resources::Shuffled(int32_t Seed)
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

    Placement Resources::Deposits(Resource What, float PatchSize, float Threshold, float Density)
    {
        return Placement{Path(What), PatchSize, Threshold, Density};
    }
}

namespace YLib::Internal
{
    std::deque<Planet>       PlanetDefs;
    std::deque<StockRequest> StockRequests;

    PlanetRuntime    PlanetTable[MaxPlanets];
    int              NumPlanets = 0;
    BiomeRuntime     BiomeTable[MaxBiomes];
    int              NumBiomes = 0;
    PlacementRuntime PlacementTable[MaxPlacements];
    int              NumPlacements = 0;

    static uint32_t Fnv1a(const std::wstring& Text)
    {
        uint32_t H = 2166136261u;
        for (wchar_t C : Text) { H ^= static_cast<uint32_t>(C); H *= 16777619u; }
        return H;
    }

    // Placement slot for What. The salt depends on owner + asset + position, not on the table order,
    // so adding one placement does not move the patches of all the others.
    static int AddPlacementSlot(const Placement& What, const std::wstring& Owner, size_t Index)
    {
        if (NumPlacements >= MaxPlacements)
        {
            Error(L"more than {} placements, {} skipped\n", MaxPlacements, What.Asset);
            return -1;
        }
        PlacementTable[NumPlacements] = {&What, Fnv1a(Owner + L"|" + What.Asset + L"|" + std::to_wstring(Index))};
        return NumPlacements++;
    }

    static std::wstring Sanitized(const std::wstring& Name)
    {
        std::wstring Out;
        for (wchar_t C : Name) Out += (std::iswalnum(C) || C == L'_') ? C : L'_';
        return Out;
    }

    bool BuildTables()
    {
        NumPlanets = NumBiomes = NumPlacements = 0;

        for (Planet& D : PlanetDefs)
        {
            if (NumPlanets >= MaxPlanets)
            {
                Error(L"more than {} planets, {} skipped\n", MaxPlanets, D.Name);
                continue;
            }
            const int Count = static_cast<int>(D.Biomes.size());
            if (Count == 0 || Count > MaxBiomesPerPlanet || NumBiomes + Count > MaxBiomes)
            {
                Error(L"{}: needs 1..{} biomes (has {}, {} left in total), planet skipped\n", D.Name, MaxBiomesPerPlanet, Count, MaxBiomes - NumBiomes);
                continue;
            }
            if (!D.Template)                 D.Template = &Templates::Terran;
            if (D.Caves.Name.empty())        D.Caves.Name = Sanitized(D.Name) + L"_Caves";

            PlanetRuntime& P = PlanetTable[NumPlanets];
            P = PlanetRuntime{};
            P.Def  = &D;
            P.Slot = NumPlanets;

            for (int i = 0; i < Count; ++i)
            {
                const Biome& B = D.Biomes[i];
                BiomeRuntime& R = BiomeTable[NumBiomes++];
                R = BiomeRuntime{};
                R.Def    = &B;
                R.Planet = &P;
                R.Index  = i;
                R.Palette.assign(B.Colors.size(), 0);
                for (size_t k = 0; k < B.Placements.size(); ++k)
                {
                    const int Slot = AddPlacementSlot(B.Placements[k], B.Name, k);
                    if (Slot >= 0) R.Placements.push_back(Slot);
                }
                P.Biomes.push_back(&R);
                QueueRegionName(B.Name, D.Template->Biome, B.RegionName);
            }

            P.CavePalette.assign(D.Caves.Colors.size(), 0);
            for (size_t k = 0; k < D.Caves.Placements.size(); ++k)
            {
                const int Slot = AddPlacementSlot(D.Caves.Placements[k], D.Caves.Name, k);
                if (Slot >= 0) P.CavePlacements.push_back(Slot);
            }
            P.Entrances.assign(static_cast<size_t>(std::clamp(D.Caves.EntranceCount, 0, MaxEntrances)), Entrance{});
            QueueRegionName(D.Caves.Name, D.Template->CaveRegionKey, D.Caves.RegionName);
            ++NumPlanets;
        }

        for (size_t i = 0; i < StockRequests.size(); ++i)
        {
            StockRequest& R = StockRequests[i];
            R.Slot = AddPlacementSlot(R.What, L"Stock|" + R.Biome, i);
        }
        return true;
    }
}
