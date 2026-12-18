/*
 * Sky.cpp - atmosphere, clouds and auroras of a spawned planet.
 *
 *   Atmosphere: plain fields on AAstroPlanet (sky, ambient and fog colours). The fog sphere is built from them
 *               by 0x141B8C2C0, which BeginPlay SKIPS for a planet spawned at runtime: SkyEnsureFog calls it.
 *   Clouds:     not part of the planet. Separate blueprint actors (cloud meshes modelled around a planet
 *               centre) the planet only points to: LowRezClouds (near) and LowRezProxyClouds (far). The planet
 *               shows / hides them itself (0x141B8F8A0).
 *   Auroras:    the mesh the game uses for seasonal events, kept on by SkySync.
 */
#include "Engine.hpp"

#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/UFunction.hpp>
#include <Unreal/AActor.hpp>
#include <Unreal/GameplayStatics.hpp>
#include <Unreal/Transform.hpp>
#include <Unreal/Quat.hpp>
#include <Unreal/UnrealFlags.hpp>

#include <cmath>
#include <optional>
#include <type_traits>

using namespace RC;
using namespace RC::Unreal;

namespace YLib::Internal
{
    static_assert(sizeof(YLib::LinearColor) == 16 && sizeof(FName) == 8, "parameter layouts below");

    // Calls a blueprint-callable function by name. Params must match the function's parameter layout.
    template<typename T>
    static bool Call(UObject* Object, const wchar_t* Function, T& Params)
    {
        UFunction* Fn = Object->GetFunctionByNameInChain(Function);
        if (!Fn || Fn->GetParmsSize() > sizeof(T)) return false;
        Object->ProcessEvent(Fn, &Params);
        return true;
    }

    static void SetScalar(UObject* Material, const wchar_t* Name, float Value)
    {
        struct { FName Name; float Value; } P{FName(Name, FNAME_Add), Value};
        Call(Material, STR("SetScalarParameterValue"), P);
    }
    static float GetScalar(UObject* Material, const wchar_t* Name)
    {
        struct { FName Name; float Return; } P{FName(Name, FNAME_Add), 0.0f};
        Call(Material, STR("K2_GetScalarParameterValue"), P);
        return P.Return;
    }
    static void SetColor(UObject* Material, const wchar_t* Name, YLib::LinearColor Value)
    {
        struct { FName Name; YLib::LinearColor Value; } P{FName(Name, FNAME_Add), Value};
        Call(Material, STR("SetVectorParameterValue"), P);
    }

    // Own copy of a mesh's material, so stock planets using the same asset keep theirs.
    static UObject* MakeMaterial(UObject* Mesh)
    {
        struct { int32_t ElementIndex; int32_t Pad; UObject* Source; FName OptionalName; UObject* Return; } P{0, 0, nullptr, FName(), nullptr};
        Call(Mesh, STR("CreateDynamicMaterialInstance"), P);
        return P.Return;
    }

    static std::vector<UObject*> MeshesOf(AActor* Actor)
    {
        std::vector<UObject*> Result;
        auto* MeshClass = UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, STR("/Script/Engine.StaticMeshComponent"));
        if (!MeshClass) return Result;
        auto Found = Actor->K2_GetComponentsByClass(MeshClass);
        for (int32_t i = 0; i < Found.Num(); ++i) if (Found[i]) Result.push_back(Found[i]);
        return Result;
    }

    static AActor* SpawnActor(UObject* WorldContext, const std::wstring& ClassPath, const FTransform& Transform)
    {
        auto* Class = UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, ClassPath.c_str());
        AActor* Actor = Class ? UGameplayStatics::BeginDeferredActorSpawnFromClass(WorldContext, Class, Transform,
                                                                                  ESpawnActorCollisionHandlingMethod::AlwaysSpawn, nullptr)
                              : nullptr;
        if (Actor)
        {
            Actor->SetFlags(RF_Transient); // never saved: spawned again on load
            UGameplayStatics::FinishSpawningActor(Actor, Transform);
        }
        if (!Actor) Error(L"sky: {}: {}\n", ClassPath, Class ? STR("spawn FAILED") : STR("NOT LOADED, skipped"));
        return Actor;
    }

    // The cloud material shades by height above the planet centre in absolute units: scale that too.
    static void SetupCloudMaterial(AActor* Actor, double Scale, const std::optional<YLib::LinearColor>& Tint)
    {
        for (UObject* Mesh : MeshesOf(Actor))
        {
            UObject* M = MakeMaterial(Mesh);
            if (!M) continue;
            for (const wchar_t* Name : {STR("Cloud Bottom Height"), STR("Cloud Bottom Falloff")})
            {
                const float Old = GetScalar(M, Name);
                if (Old > 0.0f) SetScalar(M, Name, static_cast<float>(Old * Scale));
            }
            if (Tint) SetColor(M, STR("Cloud Base Color"), *Tint);
        }
    }

    static void SetPointer(UObject* Planet, const wchar_t* Field, AActor* Value)
    {
        UObject** Slot = Planet->GetValuePtrByPropertyNameInChain<UObject*>(Field);
        if (Slot) *Slot = Value;
        else      Error(L"sky: {} not found\n", Field);
    }

    // UE rotator (degrees) -> quaternion, roll = 0 (FRotator::Quaternion).
    static FQuat Rotation(double Pitch, double Yaw)
    {
        const double H = 3.14159265358979 / 360.0;
        const double Sp = std::sin(Pitch * H), Cp = std::cos(Pitch * H), Sy = std::sin(Yaw * H), Cy = std::cos(Yaw * H);
        return FQuat(Sp * Sy, -Sp * Cy, Cp * Sy, Cp * Cy);
    }

    static bool HasOwnMaterial(UObject* Mesh)
    {
        struct { int32_t Index; int32_t Pad; UObject* Return; } P{0, 0, nullptr};
        if (!Call(Mesh, STR("GetMaterial"), P) || !P.Return) return false;
        return P.Return->GetClassPrivate()->GetName().find(STR("MaterialInstanceDynamic")) != std::wstring::npos;
    }

    // ---- atmosphere fields ------------------------------------------------------------------------------------
    static int ApplyAtmosphere(UObject* Planet, const SkySettings& S)
    {
        int Set = 0;
        auto Write = [&](const wchar_t* Field, const auto& Value)
        {
            using T = typename std::decay_t<decltype(Value)>::value_type;
            if (!Value) return;
            if (auto* P = Planet->GetValuePtrByPropertyNameInChain<T>(Field)) { *P = *Value; ++Set; }
            else Error(L"sky: {} not found\n", Field);
        };
        Write(STR("DaytimeSkyColor"), S.DaytimeSkyColor);
        Write(STR("NightSkyColor"), S.NightSkyColor);
        Write(STR("FogColorCeiling"), S.FogColorCeiling);
        Write(STR("FogColorFloor"), S.FogColorFloor);
        Write(STR("FogColorNightCeiling"), S.FogColorNightCeiling);
        Write(STR("FogColorNightFloor"), S.FogColorNightFloor);
        Write(STR("FogColorUnderground"), S.FogColorUnderground);
        Write(STR("FogSunHaloColor"), S.FogSunHaloColor);
        Write(STR("FogAtmosphereHeight"), S.FogAtmosphereHeight);
        Write(STR("FogAtmosphereThickness"), S.FogAtmosphereThickness);
        Write(STR("FogFalloff"), S.FogFalloff);
        Write(STR("FogMaxOpacity"), S.FogMaxOpacity);
        Write(STR("FogSunHaloIntensity"), S.FogSunHaloIntensity);
        Write(STR("NightSkyIntensity"), S.NightSkyIntensity);
        return Set;
    }

    // ---- internal API ------------------------------------------------------------------------------------------
    void SkyBeforeFinish(PlanetRuntime& P, UObject* Planet, UObject* WorldContext, Vector Where, double Scale)
    {
        const SkySettings& S = P.Def->Sky;
        P.Sky = SkyState{};
        Info(L"{}: {} atmosphere values set\n", P.Def->Name, ApplyAtmosphere(Planet, S));

        const FVector   Position(Where.X, Where.Y, Where.Z), Size(Scale, Scale, Scale);
        const FTransform Transform(FQuat(0, 0, 0, 1), Position, Size);
        if (!S.Clouds.empty())      P.Sky.Clouds      = SpawnActor(WorldContext, S.Clouds, Transform);
        if (!S.ProxyClouds.empty()) P.Sky.ProxyClouds = SpawnActor(WorldContext, S.ProxyClouds, Transform);
        // From here on the planet manages them: it attaches the far clouds to its proxy (0x141B6CA1B) and
        // swaps near / far when the player arrives or leaves.
        if (P.Sky.Clouds)      { SetupCloudMaterial(P.Sky.Clouds, Scale, S.CloudColor);      SetPointer(Planet, STR("LowRezClouds"), P.Sky.Clouds); }
        if (P.Sky.ProxyClouds) { SetupCloudMaterial(P.Sky.ProxyClouds, Scale, S.CloudColor); SetPointer(Planet, STR("LowRezProxyClouds"), P.Sky.ProxyClouds); }

        if (S.AuroraClass.empty()) return;
        for (const Aurora& A : S.Auroras)
        {
            AActor* Actor = SpawnActor(WorldContext, S.AuroraClass, FTransform(Rotation(A.Pitch, A.Yaw), Position, Size));
            if (!Actor) break;
            Actor->SetActorHiddenInGame(true); // SkySync shows it while the player is here
            P.Sky.AuroraActors.push_back(Actor);
            for (UObject* Mesh : MeshesOf(Actor))
            {
                P.Sky.AuroraMeshes.push_back(Mesh);
                UObject* M = MakeMaterial(Mesh);
                if (!M) continue;
                SetColor(M, STR("PrimaryColor"), A.Primary);
                SetColor(M, STR("SecondaryColor"), A.Secondary);
                SetScalar(M, STR("Ripple Deformation Intensity"), static_cast<float>(3000.0 * Scale));
            }
        }
    }

    void SkyEnsureFog(UObject* Planet)
    {
        UObject** Fog = Planet->GetValuePtrByPropertyNameInChain<UObject*>(STR("FogMesh"));
        if (!Fog || !*Fog)
        {
            Error(L"sky: planet has no FogMesh\n");
            return;
        }
        if (HasOwnMaterial(*Fog)) return; // the game did it
        auto SetupFog = reinterpret_cast<void (*)(UObject*)>(Native::Checked(Layout::RVA_Planet_SetupFog, Layout::SetupFog_Prologue));
        if (!SetupFog)
        {
            Error(L"sky: fog setup function not found (game updated?), no atmosphere\n");
            return;
        }
        SetupFog(Planet);
        if (!HasOwnMaterial(*Fog)) Error(L"sky: fog sphere still has no material instance\n");
    }

    void SkySync(PlanetRuntime& P)
    {
        auto* Flag = P.Actor->GetValuePtrByPropertyNameInChain<uint8_t>(STR("IsLocallyVisible"));
        if (!Flag) return;
        const bool bVisible = *Flag != 0;

        // The seasonal-event code of the aurora blueprint may switch the mesh off again: keep it on.
        for (UObject* Mesh : P.Sky.AuroraMeshes)
        {
            struct { bool bNewVisibility, bPropagateToChildren; } Params{true, true};
            Call(Mesh, STR("SetVisibility"), Params);
        }
        if (static_cast<int>(bVisible) == P.Sky.LastVisible) return;
        P.Sky.LastVisible = bVisible;
        for (AActor* A : P.Sky.AuroraActors) A->SetActorHiddenInGame(!bVisible);
        if (P.Sky.Clouds)      P.Sky.Clouds->SetActorHiddenInGame(!bVisible);
        if (P.Sky.ProxyClouds) P.Sky.ProxyClouds->SetActorHiddenInGame(bVisible);
        Info(L"{}: player is {} the planet\n", P.Def->Name, bVisible ? STR("on") : STR("away from"));
    }
}
