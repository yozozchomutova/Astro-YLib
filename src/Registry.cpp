/*
 * Registry.cpp - planet templates, the definitions planet mods fill in (through Api.cpp), and how
 * Start() turns them into runtime tables.
 */
#include "Internal.hpp"

#include <algorithm>
#include <cwctype>

namespace YLib::Internal
{
    // ---- templates: the game paths behind YLib::PlanetTemplate ---------------------------------------------
    static const TemplateInfo Terran{
        L"/Game/Planets/PlanetAssets/T2_Planet_Terran.T2_Planet_Terran_C",
        L"TerranVoxels",
        L"Plains",
        L"Plains 2",      // grass surface type, no custom material
        L"TerranCrust",
        120000.0,
    };

    const TemplateInfo* TemplateOf(PlanetTemplate T)
    {
        switch (T)
        {
        case PlanetTemplate::Terran: return &Terran;
        }
        return nullptr;
    }

    std::deque<PlanetDef>    PlanetDefs;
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

    std::wstring Sanitized(const std::wstring& Name)
    {
        std::wstring Out;
        for (wchar_t C : Name) Out += (std::iswalnum(C) || C == L'_') ? C : L'_';
        return Out;
    }

    bool BuildTables()
    {
        NumPlanets = NumBiomes = NumPlacements = 0;

        for (PlanetDef& Entry : PlanetDefs)
        {
            Planet& D = Entry.Def;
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
            const TemplateInfo* Tpl = TemplateOf(D.Template);
            if (!Tpl)
            {
                Error(L"{}: unknown planet template {}, planet skipped\n", D.Name, static_cast<int>(D.Template));
                continue;
            }
            if (D.Caves.Name.empty())        D.Caves.Name = Sanitized(D.Name) + L"_Caves";

            PlanetRuntime& P = PlanetTable[NumPlanets];
            P = PlanetRuntime{};
            P.Def  = &D;
            P.Tpl  = Tpl;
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
                QueueRegionName(B.Name, Tpl->Biome, B.RegionName);
            }

            P.CavePalette.assign(D.Caves.Colors.size(), 0);
            for (size_t k = 0; k < D.Caves.Placements.size(); ++k)
            {
                const int Slot = AddPlacementSlot(D.Caves.Placements[k], D.Caves.Name, k);
                if (Slot >= 0) P.CavePlacements.push_back(Slot);
            }
            P.Entrances.assign(static_cast<size_t>(std::clamp(D.Caves.EntranceCount, 0, MaxEntrances)), Entrance{});
            QueueRegionName(D.Caves.Name, Tpl->CaveRegionKey, D.Caves.RegionName);
            ++NumPlanets;
        }

        for (size_t i = 0; i < StockRequests.size(); ++i)
        {
            StockRequest& R = StockRequests[i];
            R.Slot = AddPlacementSlot(R.What, L"Stock|" + R.Owner + L"|" + R.Biome, i);
        }
        return true;
    }
}
