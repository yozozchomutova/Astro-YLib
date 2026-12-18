/*
 * Builder.cpp - turns the voxel component of a freshly spawned planet into the planet the mod described.
 * Runs on the component's first tick (game thread), before it generates any terrain.
 *
 *   a. Palette:    the planet's colours are appended to the material palette (an asset shared with the
 *                  template planet, so entries are looked up by name and only added once), then the runtime
 *                  palette is rebuilt (one MaterialInstanceDynamic per colour).
 *   b. Biomes:     per biome, a deep copy of the template biome (Sylva's "Plains") whose modifier points to
 *                  our functions: +0x88 Entry (colour, entrances), +0x90 BiomeWeight, +0x98 Height. Its layers
 *                  lose every stock placement and get ours. Then ours become the ONLY surface biomes.
 *   c. Caves:      every crust / mantle / core layer gets our cave function and placements.
 *   d. Global:     planet-wide actors are dropped, except Planet::KeepGlobalActors (landing pads).
 */
#include "Engine.hpp"

#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UnrealFlags.hpp>

#include <cstring>

using namespace RC;
using namespace RC::Unreal;

namespace YLib::Internal
{
    // All our biomes share one priority: then the engine leaves their weights alone (a lower priority
    // would lose the weight of every higher one, 0x1441E902A).
    static constexpr int32_t BiomePriority = 20;

    // ---- a. palette ---------------------------------------------------------------------------------------
    using BuildRuntimePaletteFn = void (*)(UObject* Palette, UObject* DefaultMaterial, void* DefaultMaterialsBySurfaceType);

    static void SetupPalette(PlanetRuntime& P, UObject* Component)
    {
        UObject* Palette = At<UObject*>(Component, Layout::VVC::MaterialPalette);
        if (!Palette)
        {
            Error(L"{}: planet has no material palette, colours not set\n", P.Def->Name);
            return;
        }
        RawArray& Entries = At<RawArray>(Palette, Layout::Palette::PaletteEntries);
        const int32_t TemplateIndex = FindByName(Entries, Layout::VoxelMaterial::Size, Layout::VoxelMaterial::Name,
                                                 FName(P.Def->Template->PaletteEntry, FNAME_Add));
        if (TemplateIndex < 0)
        {
            Error(L"{}: palette entry {} not found, colours not set\n", P.Def->Name, P.Def->Template->PaletteEntry);
            return;
        }
        P.FallbackPalette = TemplateIndex;

        bool bAppended = false;
        auto AddColor = [&](const std::wstring& Owner, const NamedColor& Color, int32_t& OutIndex)
        {
            const std::wstring Key = Owner + L"/" + Color.Name;
            const FName KeyName(Key.c_str(), FNAME_Add);
            int32_t Index = FindByName(Entries, Layout::VoxelMaterial::Size, Layout::VoxelMaterial::Name, KeyName);
            if (Index < 0)
            {
                if (Entries.Num >= Layout::Palette::MaxRegularEntries)
                {
                    Error(L"palette is full (128 colours), {} uses the template colour\n", Key);
                    OutIndex = TemplateIndex;
                    return;
                }
                uint8_t* Entry = AppendCopyOfElement(Palette, STR("PaletteEntries"), Layout::Palette::PaletteEntries,
                                                     Layout::VoxelMaterial::Size, TemplateIndex);
                if (!Entry) { OutIndex = TemplateIndex; return; }
                At<FName>(Entry, Layout::VoxelMaterial::Name)                = KeyName;
                At<YLib::LinearColor>(Entry, Layout::VoxelMaterial::Color)         = Color.Value;
                At<UObject*>(Entry, Layout::VoxelMaterial::MaterialInstance) = nullptr; // rebuilt below
                Index = Entries.Num - 1;
                bAppended = true;
            }
            OutIndex = Index;
        };

        for (BiomeRuntime* B : P.Biomes)
        {
            for (size_t i = 0; i < B->Def->Colors.size(); ++i) AddColor(B->Def->Name, B->Def->Colors[i], B->Palette[i]);
        }
        for (size_t i = 0; i < P.Def->Caves.Colors.size(); ++i) AddColor(P.Def->Caves.Name, P.Def->Caves.Colors[i], P.CavePalette[i]);

        if (bAppended)
        {
            auto Build = reinterpret_cast<BuildRuntimePaletteFn>(Native::Checked(Layout::RVA_Palette_BuildRuntimePalette, Layout::BuildRuntimePalette_Prologue));
            if (!Build)
            {
                Error(L"BuildRuntimePalette not found (game updated?), colours will be wrong\n");
                return;
            }
            Build(Palette, At<UObject*>(Component, Layout::VVC::DefaultMaterial),
                  reinterpret_cast<uint8_t*>(Component) + Layout::VVC::DefaultMaterialsBySurfaceType);
        }
        Info(L"{}: palette has {} colours{}\n", P.Def->Name, Entries.Num, bAppended ? STR(" (runtime palette rebuilt)") : STR(""));
    }

    // ---- b. biomes -----------------------------------------------------------------------------------------
    static UObject* NewBiomeModifier(PlanetRuntime& P, UObject* Component, int Slot)
    {
        const Biome& Def = *BiomeTable[Slot].Def;
        UObject* Modifier = NewModifier(Component, Def.Name + L"_Mod");
        if (!Modifier) return nullptr;

        // Height hints: the engine skips whole octree nodes that lie completely above / below (0x1441D6640).
        At<uint8_t>(Modifier, Layout::ProcMod::HeightRangeOutputHint + 0x0) = 1; // lower bound inclusive
        At<float>(Modifier, Layout::ProcMod::HeightRangeOutputHint + 0x4)   = P.Def->LowestGround;
        At<uint8_t>(Modifier, Layout::ProcMod::HeightRangeOutputHint + 0x8) = 1; // upper bound inclusive
        At<float>(Modifier, Layout::ProcMod::HeightRangeOutputHint + 0xC)   = P.Def->HighestGround + 200.0f;
        At<float>(Modifier, Layout::ProcMod::MaximumHeightVariationHint)    = 0.0f; // 0 = assume up to one node size

        At<void*>(Modifier, Layout::ProcMod::EntryFn)       = reinterpret_cast<void*>(BiomeEntryFn(Slot));
        At<void*>(Modifier, Layout::ProcMod::BiomeWeightFn) = reinterpret_cast<void*>(BiomeWeightFn(Slot));
        At<void*>(Modifier, Layout::ProcMod::HeightFn)      = reinterpret_cast<void*>(BiomeHeightFn(Slot));
        return Modifier;
    }

    static bool AddBiome(PlanetRuntime& P, UObject* Component, BiomeRuntime& B, int32_t TemplateIndex)
    {
        const int Slot = static_cast<int>(&B - BiomeTable);
        UObject* Modifier = NewBiomeModifier(P, Component, Slot);
        uint8_t* NewBiome = Modifier ? AppendCopyOfElement(Component, STR("SurfaceBiomes"), Layout::VVC::SurfaceBiomes,
                                                           Layout::SurfaceBiome::Size, TemplateIndex)
                                     : nullptr;
        if (!NewBiome) return false;

        At<FName>(NewBiome, Layout::SurfaceBiome::Name)                       = FName(B.Def->Name.c_str(), FNAME_Add);
        At<int32_t>(NewBiome, Layout::SurfaceBiome::Priority)                 = BiomePriority;
        At<UObject*>(NewBiome, Layout::SurfaceBiome::HeightFunction)          = Modifier;
        At<UObject*>(NewBiome, Layout::SurfaceBiome::HeightFunctionOptimized) = nullptr;
        At<UObject*>(NewBiome, Layout::SurfaceBiome::WeightFunction)          = Modifier;
        At<UObject*>(NewBiome, Layout::SurfaceBiome::WeightFunctionOptimized) = nullptr;

        UObject* Placements = NewPlacementModifier(Component, B.Def->Name + L"_Placements", B.Placements);
        RawArray& Layers = At<RawArray>(NewBiome, Layout::SurfaceBiome::Layers);
        for (int32_t i = 0; i < Layers.Num; ++i)
        {
            uint8_t* Layer = Layers.Data + static_cast<size_t>(i) * Layout::BiomeLayer::SurfaceLayerSize;
            ClearLayer(Layer);
            At<UObject*>(Layer, Layout::BiomeLayer::VoxelFunction)          = Modifier; // our colours
            At<UObject*>(Layer, Layout::BiomeLayer::VoxelFunctionOptimized) = nullptr;
            if (Placements) Native::AppendPointer(At<RawArray>(Layer, Layout::BiomeLayer::ObjectPlacementModifiers), Placements);
        }
        Info(L"{}: biome {} (\"{}\") added\n", P.Def->Name, B.Def->Name, B.Def->RegionName);
        return true;
    }

    // Makes our biomes (the last Count elements) the only surface biomes. Nothing has been generated yet,
    // so nothing points into the array. The stock elements' inner arrays leak: a few hundred bytes.
    static void KeepOnlyLast(RawArray& Biomes, int32_t Count)
    {
        constexpr int Size = Layout::SurfaceBiome::Size;
        std::memmove(Biomes.Data, Biomes.Data + static_cast<size_t>(Biomes.Num - Count) * Size, static_cast<size_t>(Count) * Size);
        Biomes.Num = Count;
    }

    // ---- c. caves ------------------------------------------------------------------------------------------------
    // The underground layers must stay where they are: the component holds pointers to them, with radii
    // computed at register time (VVC+0x19C58).
    static void SetupCaves(PlanetRuntime& P, UObject* Component)
    {
        const CaveSettings& C = P.Def->Caves;
        if (!(P.TopsoilRadius > 0.0f && P.TopsoilRadius < P.BaseRadius))
        {
            Error(L"{}: bad radii (base {}, topsoil {}), caves not changed\n", P.Def->Name, P.BaseRadius, P.TopsoilRadius);
            P.Entrances.clear();
            return;
        }
        SetupEntrances(P);

        UObject* Modifier = NewModifier(Component, C.Name + L"_Mod");
        if (!Modifier) return;
        At<void*>(Modifier, Layout::ProcMod::EntryFn) = reinterpret_cast<void*>(CaveEntryFn(P.Slot));
        UObject* Placements = NewPlacementModifier(Component, C.Name + L"_Placements", P.CavePlacements);

        uint8_t* TopLayer = nullptr;
        int Count = 0;
        for (int BiomeOffset : {Layout::VVC::CrustBiome, Layout::VVC::MantleBiome, Layout::VVC::CoreBiome})
        {
            uint8_t* Underground = reinterpret_cast<uint8_t*>(Component) + BiomeOffset;
            At<FName>(Underground, Layout::UndergroundBiome::Name) = FName(C.Name.c_str(), FNAME_Add);

            RawArray& Layers = At<RawArray>(Underground, Layout::UndergroundBiome::Layers);
            for (int32_t i = 0; i < Layers.Num; ++i, ++Count)
            {
                uint8_t* Layer = Layers.Data + static_cast<size_t>(i) * Layout::BiomeLayer::SubterraneanLayerSize;
                ClearLayer(Layer);
                At<UObject*>(Layer, Layout::BiomeLayer::VoxelFunction)          = Modifier;
                At<UObject*>(Layer, Layout::BiomeLayer::VoxelFunctionOptimized) = nullptr;
                const float Top = At<float>(Layer, Layout::BiomeLayer::TopOuter);
                if (Placements && Top > C.SolidCoreRadius) // no caves below that
                {
                    Native::AppendPointer(At<RawArray>(Layer, Layout::BiomeLayer::ObjectPlacementModifiers), Placements);
                }
                if (!TopLayer || Top > At<float>(TopLayer, Layout::BiomeLayer::TopOuter)) TopLayer = Layer;
            }
        }

        // The surface pass fades out exactly where the top cave layer fades in, which would leave a thin plug of
        // rock across the entrances. Let the top layer overlap the topsoil instead (full weight from one hill
        // height above the boundary). The cave function returns solid rock there, except for the entrances.
        if (TopLayer)
        {
            At<float>(TopLayer, Layout::BiomeLayer::TopFull)  = P.TopsoilRadius + P.Def->HighestGround;
            At<float>(TopLayer, Layout::BiomeLayer::TopOuter) = P.TopsoilRadius + P.Def->HighestGround + 1000.0f;
        }
        Info(L"{}: {} cave layers replaced, {} entrances, base radius {:.0f}, topsoil ends at {:.0f}\n",
             P.Def->Name, Count, P.Entrances.size(), P.BaseRadius, P.TopsoilRadius);
    }

    // ---- d. planet-wide actors -------------------------------------------------------------------------------------
    static void FilterGlobalModifiers(PlanetRuntime& P, UObject* Component)
    {
        At<RawArray>(Component, Layout::VVC::GlobalPlacements).Num = 0;

        UObject*  Stock = StockTemplateComponent(P.Def->Template);
        RawArray& Mods  = At<RawArray>(Component, Layout::VVC::GlobalBoundedModifiers);
        auto**    Items = reinterpret_cast<UObject**>(Mods.Data);
        int32_t   Kept  = 0;
        for (int32_t i = 0; i < Mods.Num; ++i)
        {
            UObject* Mod = Items[i];
            if (!Mod) continue;

            // ActorType is a TSoftClassPtr: { weak ptr, tag, FSoftObjectPath { FName AssetPathName, FString SubPath } }
            std::wstring Actor;
            if (auto* Type = Mod->GetValuePtrByPropertyNameInChain<uint8_t>(STR("ActorType"))) Actor = At<FName>(Type, 0x10).ToString();
            bool bKeep = false;
            for (const std::wstring& Word : P.Def->KeepGlobalActors) bKeep |= Actor.find(Word) != std::wstring::npos;
            Info(L"  global {} ({}): {}\n", Mod->GetName(), Actor, bKeep ? STR("kept") : STR("removed"));
            if (!bKeep) continue;

            // It may be limited to template biomes this planet no longer has: allow it anywhere.
            // If the stock template uses this same object, change a copy instead.
            if (Stock)
            {
                RawArray& StockMods = At<RawArray>(Stock, Layout::VVC::GlobalBoundedModifiers);
                for (int32_t k = 0; k < StockMods.Num; ++k)
                {
                    if (reinterpret_cast<UObject**>(StockMods.Data)[k] != Mod) continue;
                    Mod = UObjectGlobals::NewObject<UObject>(Component, Mod->GetClassPrivate(), NAME_None, RF_Transient, Mod);
                    break;
                }
                if (!Mod) continue;
            }
            At<RawArray>(Mod, Layout::GlobalPlacement::AllowedBiomes).Num = 0;
            Items[Kept++] = Mod;
        }
        Mods.Num = Kept;
    }

    // ---- all of it ------------------------------------------------------------------------------------------------------
    void BuildPlanet(PlanetRuntime& P, UObject* Component)
    {
        const PlanetTemplate& T = *P.Def->Template;
        RawArray& Biomes = At<RawArray>(Component, Layout::VVC::SurfaceBiomes);
        const int32_t TemplateIndex = FindByName(Biomes, Layout::SurfaceBiome::Size, Layout::SurfaceBiome::Name, FName(T.Biome, FNAME_Add));
        if (TemplateIndex < 0)
        {
            Error(L"{}: template biome {} not found, planet NOT built\n", P.Def->Name, T.Biome);
            return;
        }

        P.BaseRadius    = At<float>(Component, Layout::VVC::BaseVolumeRadius);
        P.TopsoilRadius = At<float>(Component, Layout::VVC::TopsoilRadius);

        SetupPalette(P, Component); // first: the terrain functions read the palette indices

        int32_t Added = 0;
        for (BiomeRuntime* B : P.Biomes) Added += AddBiome(P, Component, *B, TemplateIndex) ? 1 : 0;
        if (Added == 0) return;
        KeepOnlyLast(Biomes, Added);
        // use our weights exactly as they are: (w - Low) / (High - Low)
        At<float>(Component, Layout::VVC::LowWeightCutoff)  = 0.0f;
        At<float>(Component, Layout::VVC::HighWeightCutoff) = 1.0f;

        SetupCaves(P, Component);
        FilterGlobalModifiers(P, Component);
        Info(L"{}: planet ready, {} surface biomes, seed {}\n", P.Def->Name, Biomes.Num, At<int32_t>(Component, Layout::VVC::Seed));
    }
}
