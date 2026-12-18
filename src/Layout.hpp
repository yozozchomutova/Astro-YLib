/*
 * Layout.hpp - raw memory layout and native addresses the core relies on (core-internal).
 *
 * After a game update, this file (and the prologue bytes it checks) is what usually needs fixing.
 *
 * Game build: Astro-Win64-Shipping.exe, TimeDateStamp 0x6AF45078 (UE 4.27). After a game update every
 * number here has to be checked again. RVA = address - 0x140000000.
 * Every native function is called only after its first bytes ("prologue") were compared, so a changed
 * build makes the library skip the step and log an error instead of crashing.
 *
 * Normal mods never need this file. It is public for people who want to go further than the API.
 * Background for every number: docs/HowItWorks.md.
 */
#pragma once

#include <cstdint>

namespace YLib::Layout
{
    constexpr uint32_t ExpectedTimeDateStamp = 0x6AF45078;

    // ============================== Terrain2 (voxel planets) ==============================

    // UVoxelVolumeComponent vtable; slot 106 = UActorComponent::TickComponent. Chunk generation only
    // starts from TickComponent, so a component's first tick is the last safe moment to change its biomes.
    constexpr uintptr_t RVA_VoxelVolumeComponent_VTable = 0x59020B8;
    constexpr uintptr_t RVA_VVC_TickComponent           = 0x41EB3B0;
    constexpr int       VTableSlot_TickComponent        = 106;

    // UVoxelVolumeMaterialPalette::BuildRuntimePalette (name inferred)
    //   void (Palette, UMaterialInterface* DefaultMaterial, TMap<EPhysicalSurface, UMaterialInterface*>* BySurfaceType)
    // PaletteEntries -> RuntimePalette, one MaterialInstanceDynamic per entry, padded to 256.
    constexpr uintptr_t RVA_Palette_BuildRuntimePalette = 0x41F2AD0;
    constexpr uint8_t   BuildRuntimePalette_Prologue[10] = {0x48,0x89,0x5C,0x24,0x08, 0x48,0x89,0x6C,0x24,0x10};

    namespace VVC // UVoxelVolumeComponent
    {
        constexpr int Seed                          = 0x218; // int32
        constexpr int OperationMode                 = 0x22C; // 0 = Planet (biome pipeline), 1 = Basic
        constexpr int DefaultMaterial               = 0x260; // UMaterialInterface*
        constexpr int DefaultMaterialsBySurfaceType = 0x268; // TMap<EPhysicalSurface, UMaterialInterface*>
        constexpr int MaterialPalette               = 0x2D0; // UVoxelVolumeMaterialPalette* (an asset, shared!)
        constexpr int HighWeightCutoff              = 0x2F0; // float SurfaceBiomeHighWeightCutoff
        constexpr int LowWeightCutoff               = 0x2F4; // float SurfaceBiomeLowWeightCutoff
        constexpr int BaseVolumeRadius              = 0x2F8; // float, GlobalBiome+0x00 (Sylva 120000)
        constexpr int TopsoilDepth                  = 0x2FC; // float, GlobalBiome+0x04, fraction of the radius
        constexpr int GlobalPlacements              = 0x310; // TArray<UProceduralModifier*>, GlobalBiome+0x18
        constexpr int GlobalBoundedModifiers        = 0x320; // TArray<UBoundedVoxelVolumeModifier*>, GlobalBiome+0x28
        constexpr int TopsoilRadius                 = 0x338; // float, not reflected: BaseVolumeRadius * (1 - TopsoilDepth)
        constexpr int SurfaceBiomes                 = 0x340; // TArray<FSurfaceBiome>
        constexpr int CrustBiome                    = 0x350; // FUndergroundBiome
        constexpr int MantleBiome                   = 0x3A0; // FUndergroundBiome
        constexpr int CoreBiome                     = 0x3F0; // FUndergroundBiome
        // +0x19C58: TArray<FSubterraneanLayer*> built ONCE at register time with cached radii:
        // underground Layers arrays must never be moved or resized, only edited in place.
    }

    namespace SurfaceBiome // FSurfaceBiome, 0x68
    {
        constexpr int Size                    = 0x68;
        constexpr int Name                    = 0x00; // FName, also the region-name key
        constexpr int Priority                = 0x30; // int32: a lower priority loses the weight of every higher one
        constexpr int HeightFunction          = 0x38; // UProceduralModifier*, its +0x98 is called
        constexpr int HeightFunctionOptimized = 0x40;
        constexpr int WeightFunction          = 0x48; // UProceduralModifier*, its +0x90 is called ("WeightFuntion" in the game)
        constexpr int WeightFunctionOptimized = 0x50;
        constexpr int Layers                  = 0x58; // TArray<FSurfaceLayer>
    }

    namespace BiomeLayer // FBiomeLayer: start of FSurfaceLayer (0xC0) and FSubterraneanLayer (0xC8)
    {
        constexpr int SurfaceLayerSize         = 0xC0;
        constexpr int SubterraneanLayerSize    = 0xC8;
        constexpr int VoxelFunction            = 0x08; // UProceduralModifier*, its +0x88 paints the voxels
        constexpr int VoxelFunctionOptimized   = 0x10;
        constexpr int ObjectPlacementModifiers = 0x18; // TArray<UProceduralModifier*> (props, resources, POIs)
        constexpr int BoundedModifiers         = 0x28; // TArray<UBoundedVoxelVolumeModifier*> (tunnels, ...)
        constexpr int SharedBoundedModifiers   = 0x38;
        // FSubterraneanLayer only, distance from the centre: weight 1 between the Full values, 0 outside Outer
        constexpr int TopOuter    = 0xA0;
        constexpr int TopFull     = 0xA4;
        constexpr int BottomFull  = 0xA8;
        constexpr int BottomOuter = 0xAC;
    }

    namespace UndergroundBiome // FUndergroundBiome, 0x50
    {
        constexpr int Name   = 0x00; // FName, also the region-name key
        constexpr int Layers = 0x38; // TArray<FSubterraneanLayer>
    }

    namespace GlobalPlacement // UGlobalActorPlacementModifier (in GlobalBoundedModifiers)
    {
        constexpr int AllowedBiomes = 0x110; // TArray<FString>; empty = anywhere
    }

    namespace ProcMod // UProceduralModifier, 0xA0
    {
        constexpr int HeightRangeOutputHint      = 0x30; // FFloatRange: engine skips nodes fully outside it
        constexpr int MaximumHeightVariationHint = 0x40; // float
        constexpr int CustomGameWeightScalar     = 0x68; // float
        constexpr int CompiledPlacements         = 0x70; // TArray<FPlacementApply>
        constexpr int PlacementMask              = 0x80; // uint32: OR of 1 << PlacementType->Group
        constexpr int EntryFn                    = 0x88; // ____ModuleEntryPoint_<Name>
        constexpr int BiomeWeightFn              = 0x90; // ____ModuleEntryPoint_<Name>_BiomeWeight
        constexpr int HeightFn                   = 0x98; // ____ModuleEntryPoint_<Name>_Height
    }

    namespace PlacementApply // FPlacementApply, 0x10
    {
        constexpr int Size          = 0x10;
        constexpr int PlacementType = 0x00; // UProceduralPlacement* (the ObjPl_* asset)
        constexpr int DensityFn     = 0x08;
    }

    namespace Placement // UProceduralPlacement
    {
        constexpr int Group = 0x48; // uint8, selects the placement pass
    }

    namespace Palette // UVoxelVolumeMaterialPalette
    {
        constexpr int PaletteEntries    = 0x38; // TArray<FVoxelMaterial>
        constexpr int RuntimePalette    = 0x48; // TArray<FVoxelMaterial>, 256 slots
        constexpr int RegularEntryCount = 0xB0;
        constexpr int MaxRegularEntries = 128;  // 128.. are creative-paint colours
    }

    namespace VoxelMaterial // FVoxelMaterial, 0x30
    {
        constexpr int Size             = 0x30;
        constexpr int Name             = 0x00; // FName
        constexpr int Color            = 0x08; // FLinearColor
        constexpr int SurfaceType      = 0x18;
        constexpr int HardnessLevel    = 0x1C;
        constexpr int CustomMaterial   = 0x20;
        constexpr int MaterialInstance = 0x28; // transient MID, made by BuildRuntimePalette
    }

    namespace Ctx // last argument of the compiled terrain functions
    {
        constexpr int VoxelSize    = 0x00;    // float, size of a voxel at this node (cm)
        constexpr int NoiseTables  = 0x18;    // -> VVC+0x4C0
        constexpr int TablesToSeed = 0x19000; // int32 inside the tables: the planet seed
    }

    // ============================== Astro (solar system) ==============================

    // ASolarBody::SetOrbitingBody(Body, Parent, const FVector* Axis): orbit from the PROXY's position.
    constexpr uintptr_t RVA_SolarBody_SetOrbitingBody = 0x1B8F5C0;
    constexpr uint8_t   SetOrbitingBody_Prologue[10] = {0x48,0x89,0x5C,0x24,0x08, 0x57, 0x48,0x83,0xEC,0x30};

    // AAstroPlanet virtuals: (planet, FTransform*). Only the ProxyComponent (+0x810) moves along the orbit.
    constexpr int       VTable_SetProxyTransform = 0x650 / 8;
    constexpr uintptr_t RVA_SetProxyTransform    = 0x1B8A400;
    constexpr int       VTable_GetProxyTransform = 0x658 / 8;
    constexpr uintptr_t RVA_GetProxyTransform    = 0x1B7B960;

    // AAstroPlanet fog sphere setup. BeginPlay skips it for a planet spawned at runtime.
    constexpr uintptr_t RVA_Planet_SetupFog = 0x1B8C2C0;
    constexpr uint8_t   SetupFog_Prologue[16] = {0x48,0x8B,0xC4, 0x48,0x89,0x58,0x10, 0x48,0x89,0x70,0x18, 0x48,0x89,0x78,0x20, 0x55};

    namespace GatewayPlacement // AAstroPlanet.GatewayObjectPlacementProperties
    {
        constexpr int ChamberPlacementCoordinates = 0x30; // TArray<FVector>; empty = no chambers
        constexpr int Bools                       = 0x40;
        constexpr int EngineType                  = 0x50; // UClass*; null = no engine
    }

    // Gateway system. AGatesGameMode copies SolarSystem->Planets ONCE into this native map and the gate
    // handler (0x1419DD280) crashes on a planet that is missing there.
    constexpr int GatesGameMode_PlanetGateMap = 0x658; // TMap<TWeakObjectPtr<AAstroPlanet>, FPlanetGateObjects>

    constexpr uintptr_t RVA_WeakObjectPtr_Assign = 0x21DDF20; // (out weak ptr, object)
    constexpr uint8_t   WeakObjectPtr_Assign_Prologue[10] = {0x40,0x53, 0x48,0x83,0xEC,0x20, 0x48,0x8B,0xD9, 0x48};
    constexpr uintptr_t RVA_PlanetGateMap_FindId = 0x19CCBE0;  // (map, out id, key by value)
    constexpr uint8_t   PlanetGateMap_FindId_Prologue[16] = {0x48,0x89,0x5C,0x24,0x10, 0x48,0x89,0x74,0x24,0x18, 0x57, 0x41,0x56, 0x41,0x57, 0x48};
    constexpr uintptr_t RVA_PlanetGateMap_Add = 0x19B9AB0;     // (map, const key*) -> value*
    constexpr uint8_t   PlanetGateMap_Add_Prologue[16] = {0x48,0x89,0x5C,0x24,0x10, 0x48,0x89,0x74,0x24,0x18, 0x57, 0x48,0x83,0xEC,0x30, 0x48};
    constexpr uintptr_t RVA_GateStateArray_AddUnique = 0x19CD180; // (TArray<0x18 elements>*, planet)
    constexpr uint8_t   GateStateArray_AddUnique_Prologue[10] = {0x48,0x89,0x5C,0x24,0x08, 0x57, 0x48,0x83,0xEC,0x40};
}
