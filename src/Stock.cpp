/*
 * Stock.cpp - extra placements on stock planets (EXPERIMENTAL).
 *
 * Same mechanism as the placements of a spawned planet: a new UProceduralModifier with our
 * m_compiledPlacements is appended to every layer's ObjectPlacementModifiers. The layer arrays belong to
 * this component instance (the assets they point to are shared and stay untouched).
 */
#include "Engine.hpp"

#include <YLib/Stock.hpp>

#include <map>

using namespace RC;
using namespace RC::Unreal;

namespace YLib
{
    const wchar_t* Stock::ComponentName(StockPlanet Planet)
    {
        switch (Planet)
        {
        case StockPlanet::Sylva:   return L"TerranVoxels";
        case StockPlanet::Desolo:  return L"TerranMoonVoxels";
        case StockPlanet::Calidor: return L"AridVoxels";
        case StockPlanet::Vesania: return L"ExoticVoxels";
        case StockPlanet::Novus:   return L"ExoticMoonVoxels";
        case StockPlanet::Glacio:  return L"TundraVoxels";
        case StockPlanet::Atrox:   return L"RadiatedVoxels";
        }
        return L"";
    }

    void Stock::AddPlacement(StockPlanet Planet, const std::wstring& BiomeName, const Placement& What)
    {
        Internal::StockRequests.push_back({Planet, BiomeName, What});
    }
}

namespace YLib::Internal
{
    // Layers of the biome called Name (surface first, then crust / mantle / core). Null if there is none.
    static RawArray* FindLayers(UObject* Component, const FName& Name, int32_t& OutLayerSize)
    {
        RawArray& Surface = At<RawArray>(Component, Layout::VVC::SurfaceBiomes);
        const int32_t Index = FindByName(Surface, Layout::SurfaceBiome::Size, Layout::SurfaceBiome::Name, Name);
        if (Index >= 0)
        {
            OutLayerSize = Layout::BiomeLayer::SurfaceLayerSize;
            return &At<RawArray>(Surface.Data + static_cast<size_t>(Index) * Layout::SurfaceBiome::Size, Layout::SurfaceBiome::Layers);
        }
        for (int Offset : {Layout::VVC::CrustBiome, Layout::VVC::MantleBiome, Layout::VVC::CoreBiome})
        {
            uint8_t* Underground = reinterpret_cast<uint8_t*>(Component) + Offset;
            if (At<FName>(Underground, Layout::UndergroundBiome::Name) == Name)
            {
                OutLayerSize = Layout::BiomeLayer::SubterraneanLayerSize;
                return &At<RawArray>(Underground, Layout::UndergroundBiome::Layers);
            }
        }
        return nullptr;
    }

    static std::wstring BiomeNames(UObject* Component)
    {
        std::wstring Names;
        RawArray& Surface = At<RawArray>(Component, Layout::VVC::SurfaceBiomes);
        for (int32_t i = 0; i < Surface.Num; ++i)
        {
            Names += At<FName>(Surface.Data + static_cast<size_t>(i) * Layout::SurfaceBiome::Size, Layout::SurfaceBiome::Name).ToString() + L", ";
        }
        for (int Offset : {Layout::VVC::CrustBiome, Layout::VVC::MantleBiome, Layout::VVC::CoreBiome})
        {
            Names += At<FName>(reinterpret_cast<uint8_t*>(Component) + Offset, Layout::UndergroundBiome::Name).ToString() + L", ";
        }
        return Names;
    }

    void ApplyStockPlacements(UObject* Component)
    {
        if (StockRequests.empty()) return;
        const std::wstring Name = Component->GetNamePrivate().ToString();

        // biome -> placement slots, for this component
        std::map<std::wstring, std::vector<int>> ByBiome;
        for (const StockRequest& R : StockRequests)
        {
            if (R.Slot >= 0 && Name == Stock::ComponentName(R.Planet)) ByBiome[R.Biome].push_back(R.Slot);
        }

        for (auto& [Biome, Slots] : ByBiome)
        {
            int32_t LayerSize = 0;
            RawArray* Layers = FindLayers(Component, FName(Biome.c_str(), FNAME_Add), LayerSize);
            if (!Layers)
            {
                Error(L"stock: {} has no biome {}. It has: {}\n", Name, Biome, BiomeNames(Component));
                continue;
            }
            // Named after the mod: two mods must never create the same name under the same component.
            UObject* Modifier = NewPlacementModifier(Component, L"YLib_" + ModTag + L"_" + Biome, Slots);
            if (!Modifier) continue;
            for (int32_t i = 0; i < Layers->Num; ++i)
            {
                uint8_t* Layer = Layers->Data + static_cast<size_t>(i) * LayerSize;
                Native::AppendPointer(At<RawArray>(Layer, Layout::BiomeLayer::ObjectPlacementModifiers), Modifier);
            }
            Info(L"stock: {} / {}: {} placement(s) added to {} layer(s)\n", Name, Biome, Slots.size(), Layers->Num);
        }
    }
}
