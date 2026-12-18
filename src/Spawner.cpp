/*
 * Spawner.cpp - adds the mod's planets to a running world.
 *
 * Game facts this relies on (exe build 0x6AF45078, see docs/HowItWorks.md):
 *   - Planets are AAstroPlanet actors placed in the level; nothing creates them in code.
 *   - USolarSystem::Init (0x141B7A6A0) fills Planets / SolarBodies ONCE per world, so a later planet is
 *     added by hand. AGatesGameMode init (0x1419D2130) does the same for its gateway table, and the gate
 *     handler (0x1419DD280) crashes on a planet missing there.
 *   - A planet actor never moves. The orbit only moves its ProxyComponent (what you see from space).
 *     SetOrbitingBody (0x141B8F5C0) turns "where the proxy is now" into the orbit.
 *   - The actor must stand close to the level origin: far away, float steps get too coarse for the
 *     character's ground check (walking jitter). Stock planets stand at X = -3M .. 3M (Y = Z = 0),
 *     the solar control room at (-816040, -816040, 0). Our slots keep 1M from those and stay below
 *     1 048 576 from the origin (float step 0.0625 or less).
 */
#include "Engine.hpp"

#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/AActor.hpp>
#include <Unreal/GameplayStatics.hpp>
#include <Unreal/Transform.hpp>
#include <Unreal/Quat.hpp>
#include <Unreal/FText.hpp>
#include <Unreal/UnrealFlags.hpp>
#include <Unreal/CoreUObject/UObject/UnrealType.hpp>

#include <cmath>
#include <iterator>

using namespace RC;
using namespace RC::Unreal;

namespace YLib::Internal
{
    // Planet::Slot -> where the actor stands. Slot 0 is tested in game; the others follow the same rules.
    static const Vector Slots[] = {
        { 500000.0,  870000.0,       0.0},
        {-500000.0,  870000.0,       0.0},
        { 500000.0, -870000.0,       0.0},
        { 500000.0,       0.0,  870000.0},
        {-500000.0,       0.0,  870000.0},
        { 500000.0,       0.0, -870000.0},
        {-500000.0,       0.0, -870000.0},
    };
    static constexpr int    NumSlots      = static_cast<int>(std::size(Slots));
    static constexpr double SlotTakenDist = 100000.0; // another body this close = slot taken

    // ---- state of this world --------------------------------------------------------------------------
    struct StockTemplate { const PlanetTemplate* Template; UObject* Component; };
    static std::vector<StockTemplate> StockTemplates;

    void ForgetWorld()
    {
        StockTemplates.clear();
        for (int i = 0; i < NumPlanets; ++i)
        {
            PlanetRuntime& P = PlanetTable[i];
            P.Actor     = nullptr;
            P.Built     = false;
            P.SyncTicks = 0;
            P.Sky       = SkyState{};
        }
    }

    UObject* StockTemplateComponent(const PlanetTemplate* Template)
    {
        for (const StockTemplate& S : StockTemplates) if (S.Template == Template) return S.Component;
        return nullptr;
    }

    // ---- small helpers -------------------------------------------------------------------------------------
    static Vector Sub(Vector A, Vector B) { return {A.X - B.X, A.Y - B.Y, A.Z - B.Z}; }
    static Vector Add(Vector A, Vector B) { return {A.X + B.X, A.Y + B.Y, A.Z + B.Z}; }
    static Vector Mul(Vector A, double S) { return {A.X * S, A.Y * S, A.Z * S}; }
    static double Dot(Vector A, Vector B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
    static Vector Cross(Vector A, Vector B) { return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X}; }
    static double Length(Vector A) { return std::sqrt(Dot(A, A)); }

    // Rodrigues: rotate V around unit axis K by Angle radians.
    static Vector Rotate(Vector V, Vector K, double Angle)
    {
        const double C = std::cos(Angle), S = std::sin(Angle);
        return Add(Add(Mul(V, C), Mul(Cross(K, V), S)), Mul(K, Dot(K, V) * (1.0 - C)));
    }

    static Vector ActorLocation(UObject* Actor)
    {
        const FVector L = static_cast<AActor*>(Actor)->K2_GetActorLocation();
        return {L.X(), L.Y(), L.Z()};
    }

    template<typename T>
    static T* Field(UObject* Object, const wchar_t* Name) { return Object->GetValuePtrByPropertyNameInChain<T>(Name); }

    static UWorld* WorldOf(UObject* Actor) { return static_cast<AActor*>(Actor)->GetWorld(); }

    // ---- registration ----------------------------------------------------------------------------------------
    // Adds Planet to the world's USolarSystem (what USolarSystem::Init does for the level's planets).
    static void RegisterInSolarSystem(UObject* Planet, UWorld* World)
    {
        std::vector<UObject*> All;
        UObjectGlobals::FindAllOf(STR("SolarSystem"), All);
        UObject* SolarSystem = nullptr;
        for (UObject* S : All)
        {
            if (IsTemplateOrDefault(S)) continue;
            UObject** W = Field<UObject*>(S, STR("World"));
            if (W && *W == reinterpret_cast<UObject*>(World)) { SolarSystem = S; break; }
        }
        auto* Bodies  = SolarSystem ? Field<RawArray>(SolarSystem, STR("SolarBodies")) : nullptr;
        auto* Planets = SolarSystem ? Field<RawArray>(SolarSystem, STR("Planets")) : nullptr;
        if (!Bodies || !Planets)
        {
            Error(L"no SolarSystem for this world, planet not registered\n");
            return;
        }
        Native::AddUniquePointer(*Bodies, Planet);
        Native::AddUniquePointer(*Planets, Planet);
        Info(L"registered in SolarSystem ({} bodies, {} planets)\n", Bodies->Num, Planets->Num);
    }

    // Adds Planet to the gateway system's per-planet tables (what AGatesGameMode init does). Without it,
    // anything gateway-related crashes (also sending the rocket there).
    static void RegisterWithGates(UObject* Planet, UWorld* World)
    {
        using WeakAssignFn = void* (*)(uint64_t* OutWeak, UObject* Object);
        using FindIdFn     = int32_t* (*)(void* Map, int32_t* OutId, uint64_t Key);
        using MapAddFn     = void* (*)(void* Map, const uint64_t* Key);
        using StateAddFn   = void* (*)(void* Array, UObject* Planet);

        auto WeakAssign = reinterpret_cast<WeakAssignFn>(Native::Checked(Layout::RVA_WeakObjectPtr_Assign, Layout::WeakObjectPtr_Assign_Prologue));
        auto FindId     = reinterpret_cast<FindIdFn>(Native::Checked(Layout::RVA_PlanetGateMap_FindId, Layout::PlanetGateMap_FindId_Prologue));
        auto MapAdd     = reinterpret_cast<MapAddFn>(Native::Checked(Layout::RVA_PlanetGateMap_Add, Layout::PlanetGateMap_Add_Prologue));
        auto StateAdd   = reinterpret_cast<StateAddFn>(Native::Checked(Layout::RVA_GateStateArray_AddUnique, Layout::GateStateArray_AddUnique_Prologue));
        if (!WeakAssign || !FindId || !MapAdd || !StateAdd)
        {
            Error(L"gate functions not found (game updated?), gateways NOT registered\n");
            return;
        }

        std::vector<UObject*> Modes;
        UObjectGlobals::FindAllOf(STR("GatesGameMode"), Modes); // also finds the blueprint subclass
        int Registered = 0;
        for (UObject* Mode : Modes)
        {
            if (IsTemplateOrDefault(Mode) || WorldOf(Mode) != World) continue;

            // 1) GameMode+0x658: TMap<TWeakObjectPtr<AAstroPlanet>, FPlanetGateObjects>
            void* Map = reinterpret_cast<uint8_t*>(Mode) + Layout::GatesGameMode_PlanetGateMap;
            uint64_t Key = 0;
            WeakAssign(&Key, Planet);
            int32_t Id = -1;
            FindId(Map, &Id, Key);
            if (Id == -1) MapAdd(Map, &Key);

            // 2) GameState.ReplicationData: two arrays of {Planet, ...} (0x18 bytes per element)
            bool bState = false;
            if (UObject** State = Field<UObject*>(Mode, STR("GameState")); State && *State)
            {
                if (uint8_t* Rep = Field<uint8_t>(*State, STR("ReplicationData")))
                {
                    StateAdd(Rep + 0x00, Planet);
                    StateAdd(Rep + 0x18, Planet);
                    bState = true;
                }
            }
            Info(L"gateways: {} {}, game state {}\n", Id == -1 ? STR("added to") : STR("already in"), Mode->GetName(),
                 bState ? STR("updated") : STR("NOT found"));
            ++Registered;
        }
        if (Registered == 0) Error(L"no GatesGameMode in this world, gateways NOT registered\n");
    }

    // ---- spawning helpers ----------------------------------------------------------------------------------
    // Moves the planet's proxy (not the actor) to Pos, through the planet's own virtual functions.
    static bool SetProxyLocation(UObject* Planet, Vector Pos)
    {
        struct alignas(16) NativeTransform { float Rotation[4]; float Translation[4]; float Scale[4]; };

        void** VTable = *reinterpret_cast<void***>(Planet);
        void* Get = VTable[Layout::VTable_GetProxyTransform];
        void* Set = VTable[Layout::VTable_SetProxyTransform];
        if (Get != reinterpret_cast<void*>(Native::ExeBase() + Layout::RVA_GetProxyTransform) ||
            Set != reinterpret_cast<void*>(Native::ExeBase() + Layout::RVA_SetProxyTransform))
        {
            Error(L"proxy functions not found, orbit not set\n");
            return false;
        }
        UObject** Proxy = Field<UObject*>(Planet, STR("ProxyComponent"));
        if (!Proxy || !*Proxy)
        {
            Error(L"no ProxyComponent, orbit not set\n");
            return false;
        }
        NativeTransform T{};
        reinterpret_cast<void* (*)(UObject*, NativeTransform*)>(Get)(Planet, &T);
        T.Translation[0] = static_cast<float>(Pos.X);
        T.Translation[1] = static_cast<float>(Pos.Y);
        T.Translation[2] = static_cast<float>(Pos.Z);
        reinterpret_cast<void (*)(UObject*, const NativeTransform*)>(Set)(Planet, &T);
        return true;
    }

    static void SetOrbitingBody(UObject* Body, UObject* Parent, const float Axis[3])
    {
        auto Fn = reinterpret_cast<void (*)(UObject*, UObject*, const float*)>(
            Native::Checked(Layout::RVA_SolarBody_SetOrbitingBody, Layout::SetOrbitingBody_Prologue));
        if (Fn) Fn(Body, Parent, Axis);
        else    Error(L"SetOrbitingBody not found (game updated?), orbit not set\n");
    }

    // No gateway chambers, no engine in the core. Before FinishSpawningActor: the planet makes its chambers
    // while it starts up (0x141B86940).
    static void RemoveGateways(UObject* Planet)
    {
        auto* Props = Field<uint8_t>(Planet, STR("GatewayObjectPlacementProperties"));
        if (!Props)
        {
            Error(L"GatewayObjectPlacementProperties not found, gateways stay\n");
            return;
        }
        At<RawArray>(Props, Layout::GatewayPlacement::ChamberPlacementCoordinates).Num = 0;
        Props[Layout::GatewayPlacement::Bools] = 0;
        At<UObject*>(Props, Layout::GatewayPlacement::EngineType) = nullptr;
    }

    static void ClearBool(UObject* Object, const wchar_t* Name)
    {
        if (auto* P = CastField<FBoolProperty>(Object->GetPropertyByNameInChain(Name))) P->SetPropertyValueInContainer(Object, false);
        else Error(L"{} not found\n", Name);
    }

    // While this object exists, planets built from the template blueprint get our size. It must be there
    // when the component registers: that computes every layer radius (0x1441E07D0), and the fog is sized
    // from it too. The stock template was built long ago; the old values are put back at once.
    struct ScopedPlanetSize
    {
        uint8_t* Voxels = nullptr;
        float    OldRadius = 0.0f, OldTopsoil = 0.0f;

        ScopedPlanetSize(const PlanetTemplate& T, float Radius, float Topsoil)
        {
            const std::wstring Archetype = std::wstring(T.ClassPath) + L":" + T.VoxelComponent + L"_GEN_VARIABLE";
            auto* V = reinterpret_cast<uint8_t*>(UObjectGlobals::StaticFindObject<UObject*>(nullptr, nullptr, Archetype.c_str()));
            if (!V) // the same object, looked up through its class
            {
                if (UObject* Class = UObjectGlobals::StaticFindObject<UObject*>(nullptr, nullptr, T.ClassPath))
                {
                    const std::wstring Name = std::wstring(T.VoxelComponent) + L"_GEN_VARIABLE";
                    V = reinterpret_cast<uint8_t*>(UObjectGlobals::StaticFindObject<UObject*>(nullptr, Class, Name.c_str()));
                }
            }
            if (V) OldRadius = At<float>(V, Layout::VVC::BaseVolumeRadius);
            if (!V || OldRadius < 10000.0f || OldRadius > 400000.0f)
            {
                Error(L"template voxel component not found, planet size not changed\n");
                return;
            }
            Voxels     = V;
            OldTopsoil = At<float>(V, Layout::VVC::TopsoilDepth);
            Write(Radius, Topsoil);
        }
        ~ScopedPlanetSize() { if (Voxels) Write(OldRadius, OldTopsoil); }
        void Write(float Radius, float Topsoil)
        {
            At<float>(Voxels, Layout::VVC::BaseVolumeRadius) = Radius;
            At<float>(Voxels, Layout::VVC::TopsoilDepth)     = Topsoil;
        }
    };

    // First free slot from Planet::Slot on. A slot is taken when any solar body stands there (another mod's planet).
    static int ChooseSlot(const PlanetRuntime& P, UWorld* World)
    {
        std::vector<UObject*> Bodies;
        UObjectGlobals::FindAllOf(STR("SolarBody"), Bodies);
        const int First = ((P.Def->Slot % NumSlots) + NumSlots) % NumSlots;
        for (int k = 0; k < NumSlots; ++k)
        {
            const int Slot = (First + k) % NumSlots;
            bool bTaken = false;
            for (UObject* B : Bodies)
            {
                if (IsTemplateOrDefault(B) || WorldOf(B) != World) continue;
                if (Length(Sub(ActorLocation(B), Slots[Slot])) < SlotTakenDist) { bTaken = true; break; }
            }
            if (bTaken) continue;
            if (k > 0) Warn(L"{}: slot {} is taken (another mod?), using slot {}. Saves made on this planet may put the player in empty space.\n",
                            P.Def->Name, First, Slot);
            return Slot;
        }
        return -1;
    }

    // ---- the spawn -------------------------------------------------------------------------------------------
    static UObject* Spawn(PlanetRuntime& P, UObject* Template, UObject* Sun, Vector SunPos, Vector Where)
    {
        const Planet& D = *P.Def;
        auto* Class = UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, D.Template->ClassPath);
        if (!Class)
        {
            Error(L"{}: class {} not loaded\n", D.Name, D.Template->ClassPath);
            return nullptr;
        }

        // Orbit plane / axis: the template's. Position of the proxy: the template's direction from the sun,
        // turned OrbitAngle around the axis, at OrbitDistance.
        float Axis[3] = {0.0f, 0.0f, 1.0f};
        if (auto* A = Field<float>(Template, STR("ActiveOrbitAxis")); A && (A[0] != 0.0f || A[1] != 0.0f || A[2] != 0.0f))
        {
            Axis[0] = A[0]; Axis[1] = A[1]; Axis[2] = A[2];
        }
        Vector K{Axis[0], Axis[1], Axis[2]};
        K = Mul(K, 1.0 / Length(K));
        const Vector FromSun = Sub(ActorLocation(Template), SunPos);
        const double TemplateDistance = Length(FromSun);
        if (TemplateDistance < 1.0)
        {
            Error(L"template planet sits on the sun?\n");
            return nullptr;
        }
        const Vector Dir   = Rotate(Mul(FromSun, 1.0 / TemplateDistance), K, D.OrbitAngle * 3.14159265358979 / 180.0);
        const Vector Orbit = Add(SunPos, Mul(Dir, D.OrbitDistance));

        FTransform SpawnTransform(FQuat(0, 0, 0, 1), FVector(Where.X, Where.Y, Where.Z), FVector(1, 1, 1));
        AActor* Planet = UGameplayStatics::BeginDeferredActorSpawnFromClass(Template, Class, SpawnTransform,
                                                                            ESpawnActorCollisionHandlingMethod::AlwaysSpawn, nullptr);
        if (!Planet)
        {
            Error(L"{}: BeginDeferredActorSpawnFromClass failed\n", D.Name);
            return nullptr;
        }

        // Before BeginPlay / construction script.
        if (auto* F = Field<UObject*>(Planet, STR("OrbitingBody"))) *F = Sun;
        if (auto* F = Field<int32_t>(Planet, STR("Seed")))          *F = D.Seed;
        if (auto* F = Field<FText>(Planet, STR("Name")))            *F = FText(D.Name.c_str());
        if (auto* F = Field<float>(Planet, STR("WorldSize")))       *F = D.WorldSize;
        ClearBool(Planet, STR("IsStartingPlanet")); // copied from Sylva: new players would start here
        RemoveGateways(Planet);
        SkyBeforeFinish(P, Planet, Template, Where, D.Radius / D.Template->CloudRadius);
        Planet->SetFlags(RF_Transient); // never saved: it is spawned again on every load

        {
            ScopedPlanetSize Size(*D.Template, D.Radius, D.TopsoilDepth);
            UGameplayStatics::FinishSpawningActor(Planet, SpawnTransform);
        }
        SkyEnsureFog(Planet);

        if (auto* Volume = Field<UObject*>(Planet, STR("PlanetaryVoxelVolume")); Volume && *Volume)
        {
            const float Radius = At<float>(*Volume, Layout::VVC::BaseVolumeRadius);
            if (Radius != D.Radius) Error(L"{}: radius is {:.0f}, wanted {:.0f}\n", D.Name, Radius, D.Radius);
        }

        // What the game does for its own late body (the solar control room). It reads the proxy's position.
        if (SetProxyLocation(Planet, Orbit)) SetOrbitingBody(Planet, Sun, Axis);

        Info(L"{}: spawned {} at ({:.0f}, {:.0f}, {:.0f}), orbit {:.0f} around the sun\n", D.Name, Planet->GetName(), Where.X, Where.Y, Where.Z, D.OrbitDistance);
        return Planet;
    }

    void SpawnPlanets(const PlanetTemplate* T, UObject* TemplateComponent)
    {
        StockTemplates.push_back({T, TemplateComponent});

        UObject* Template = TemplateComponent->GetOuterPrivate(); // the planet actor owning the component
        if (!Template) return;
        UWorld* World = WorldOf(Template);
        UObject** SunPtr = Field<UObject*>(Template, STR("OrbitingBody"));
        UObject*  Sun    = SunPtr ? *SunPtr : nullptr;
        if (!World || !Sun)
        {
            Error(L"template planet has no world or no sun, planets not spawned\n");
            return;
        }
        const Vector SunPos = ActorLocation(Sun);

        for (int i = 0; i < NumPlanets; ++i)
        {
            PlanetRuntime& P = PlanetTable[i];
            if (P.Def->Template != T || P.Actor) continue;
            const int Slot = ChooseSlot(P, World);
            if (Slot < 0)
            {
                Error(L"{}: no free slot left, planet not spawned\n", P.Def->Name);
                continue;
            }
            UObject* Planet = Spawn(P, Template, Sun, SunPos, Slots[Slot]);
            if (!Planet) continue;
            P.Actor = Planet;
            RegisterInSolarSystem(Planet, World);
            RegisterWithGates(Planet, World);
        }
    }
}
