/*
 * Hook.cpp - Start(), Stop() and the one hook everything hangs on.
 *
 * Slot 106 (TickComponent) of UVoxelVolumeComponent's vtable is swapped for Hooked_TickComponent.
 * Chunk generation only starts from TickComponent, so a planet's first tick is the last safe moment to
 * change its biomes. If another mod hooked the slot first, the core chains to it.
 */
#include "Engine.hpp"

#include <Unreal/AActor.hpp>

#include <unordered_set>

using namespace RC;
using namespace RC::Unreal;

namespace YLib::Internal
{
    std::wstring LogPrefix = L"[YLib] ";

    using TickComponentFn = void (*)(UObject* This, float DeltaTime, int32_t TickType, void* ThisTickFunction);

    static TickComponentFn Original    = nullptr;
    static void**          PatchedSlot = nullptr;

    // ---- per world -----------------------------------------------------------------------------------------
    static UWorld*                      CurrentWorld = nullptr;
    static std::unordered_set<UObject*> Seen;         // components whose first tick was handled
    struct TemplateEntry { FName Component; const TemplateInfo* Template; };
    static std::vector<TemplateEntry>   KnownTemplates; // the templates our planets are copied from

    static void OnNewWorld(UWorld* World)
    {
        CurrentWorld = World;
        Seen.clear();
        ForgetWorld();
        RequeueRegionNames();
    }

    static void OnTick(UObject* Component)
    {
        if (At<uint8_t>(Component, Layout::VVC::OperationMode) != 0) return; // not a biome planet
        UObject* Actor = Component->GetOuterPrivate();
        if (!Actor) return;
        UWorld* World = static_cast<AActor*>(Actor)->GetWorld();
        if (!World) return;
        if (World != CurrentWorld) OnNewWorld(World);

        // one of ours: build it on the first tick, keep its sky in step after that
        for (int i = 0; i < NumPlanets; ++i)
        {
            PlanetRuntime& P = PlanetTable[i];
            if (P.Actor != Actor) continue;
            if (!P.Built)
            {
                P.Built = true;
                BuildPlanet(P, Component);
            }
            if (++P.SyncTicks >= 30) // twice a second is plenty
            {
                P.SyncTicks = 0;
                SkySync(P);
            }
            return;
        }

        // a stock planet: only its first tick matters
        if (!Seen.insert(Component).second) return;
        if (IsTransient(Actor)) return; // a planet spawned at runtime (by another mod)

        ApplyStockPlacements(Component);
        const FName Name = Component->GetNamePrivate();
        for (const TemplateEntry& T : KnownTemplates)
        {
            if (Name == T.Component) SpawnPlanets(T.Template, Component);
        }
    }

    static void Hooked_TickComponent(UObject* This, float DeltaTime, int32_t TickType, void* ThisTickFunction)
    {
        OnTick(This);
        RetryRegionNames();
        Original(This, DeltaTime, TickType, ThisTickFunction);
    }

    // ---- start / stop ------------------------------------------------------------------------------------------
    static bool InstallHook()
    {
        void** VTable = reinterpret_cast<void**>(Native::ExeBase() + Layout::RVA_VoxelVolumeComponent_VTable);
        void** Slot   = &VTable[Layout::VTableSlot_TickComponent];
        void*  Current = *Slot;
        if (Current == reinterpret_cast<void*>(Native::ExeBase() + Layout::RVA_VVC_TickComponent))
        {
            // the game's own function: we are the first
        }
        else if (!Native::IsInsideExe(Current))
        {
            Info(L"TickComponent is already hooked by another mod, chaining after it\n");
        }
        else
        {
            Error(L"vtable slot does not hold TickComponent (game updated?), library disabled\n");
            return false;
        }
        Original = reinterpret_cast<TickComponentFn>(Current);
        if (!Native::WritePointer(Slot, reinterpret_cast<void*>(&Hooked_TickComponent)))
        {
            Error(L"could not write the vtable slot, library disabled\n");
            return false;
        }
        PatchedSlot = Slot;
        return true;
    }
}

namespace YLib::Internal
{
    bool Start()
    {
        if (PatchedSlot) return true;
        if (PlanetDefs.empty() && StockRequests.empty())
        {
            Info(L"core {}: no planet mods registered anything, hook not installed\n", YLIB_VERSION);
            return true;
        }

        if (Native::ExeTimeDateStamp() != Layout::ExpectedTimeDateStamp)
        {
            Error(L"unknown game build (TimeDateStamp {:X}, expected {:X}), YLib does nothing\n",
                  Native::ExeTimeDateStamp(), Layout::ExpectedTimeDateStamp);
            return false;
        }
        if (!BuildTables()) return false;

        KnownTemplates.clear();
        for (int i = 0; i < NumPlanets; ++i)
        {
            const TemplateInfo* T = PlanetTable[i].Tpl;
            bool bKnown = false;
            for (const TemplateEntry& E : KnownTemplates) bKnown |= E.Template == T;
            if (!bKnown) KnownTemplates.push_back({FName(T->VoxelComponent, FNAME_Add), T});
        }

        if (!InstallHook()) return false;
        Info(L"core {} ready: {} planet(s), {} biome(s), {} placement(s), {} stock change(s)\n",
             YLIB_VERSION, NumPlanets, NumBiomes, NumPlacements, StockRequests.size());
        return true;
    }

    void Stop()
    {
        if (!PatchedSlot) return;
        if (*PatchedSlot == reinterpret_cast<void*>(&Hooked_TickComponent))
        {
            Native::WritePointer(PatchedSlot, reinterpret_cast<void*>(Original));
        }
        else
        {
            // Another mod chained after us and still calls into this DLL: leaving the hook in is safer.
            Warn(L"another mod hooked TickComponent after this one, hook left in place\n");
            return;
        }
        PatchedSlot = nullptr;
    }
}
