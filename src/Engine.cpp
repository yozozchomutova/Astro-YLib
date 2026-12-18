/*
 * Engine.cpp - see Engine.hpp.
 */
#include "Engine.hpp"

#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/UClass.hpp>
#include <Unreal/FField.hpp>
#include <Unreal/FProperty.hpp>
#include <Unreal/UnrealFlags.hpp>
#include <Unreal/CoreUObject/UObject/UnrealType.hpp>

#include <cstring>
#include <cwctype>

using namespace RC;
using namespace RC::Unreal;

namespace YLib::Internal
{
    int32_t FindByName(RawArray& Array, int32_t ElementSize, int32_t NameOffset, const FName& Name)
    {
        for (int32_t i = 0; i < Array.Num; ++i)
        {
            if (At<FName>(Array.Data + static_cast<size_t>(i) * ElementSize, NameOffset) == Name) return i;
        }
        return -1;
    }

    uint8_t* AppendCopyOfElement(UObject* Owner, const wchar_t* PropertyName, int32_t ExpectedOffset,
                                 int32_t ExpectedElementSize, int32_t TemplateIndex)
    {
        auto* ArrayProp = CastField<FArrayProperty>(Owner->GetPropertyByNameInChain(PropertyName));
        if (!ArrayProp || ArrayProp->GetOffset_Internal() != ExpectedOffset)
        {
            Error(L"{} missing or moved (game updated?)\n", PropertyName);
            return nullptr;
        }
        FProperty* Inner = ArrayProp->GetInner();
        if (!Inner || Inner->GetElementSize() != ExpectedElementSize)
        {
            Error(L"element size of {} changed (game updated?)\n", PropertyName);
            return nullptr;
        }

        RawArray& Array = At<RawArray>(Owner, ExpectedOffset);
        if (TemplateIndex < 0 || TemplateIndex >= Array.Num) return nullptr;

        // FName, TArray and raw pointers are bitwise-relocatable, so growing with Realloc is fine.
        uint8_t* NewElement = Native::AddUninitialized(Array, ExpectedElementSize);
        std::memset(NewElement, 0, ExpectedElementSize);
        Inner->InitializeValue(NewElement);
        Inner->CopyCompleteValue(NewElement, Array.Data + static_cast<size_t>(TemplateIndex) * ExpectedElementSize);
        return NewElement;
    }

    UObject* NewModifier(UObject* Outer, const std::wstring& RequestedName)
    {
        std::wstring Name; // object names must not contain '.', ':', '/', spaces ...
        for (wchar_t C : RequestedName) Name += (std::iswalnum(C) || C == L'_') ? C : L'_';

        auto* ModifierClass = UObjectGlobals::StaticFindObject<UClass*>(nullptr, nullptr, STR("/Script/Terrain2.ProceduralModifier"));
        // The layers (UPROPERTYs) reference the modifier, so the garbage collector keeps it alive.
        UObject* Modifier = ModifierClass ? UObjectGlobals::NewObject<UObject>(Outer, ModifierClass, FName(Name.c_str(), FNAME_Add), RF_Transient) : nullptr;
        if (!Modifier) Error(L"could not create modifier {}\n", Name);
        return Modifier;
    }

    UObject* NewPlacementModifier(UObject* Outer, const std::wstring& Name, const std::vector<int>& Slots)
    {
        if (Slots.empty()) return nullptr;
        UObject* Modifier = NewModifier(Outer, Name);
        if (!Modifier) return nullptr;

        // m_compiledPlacements, allocated with GMalloc like the engine's own TArray (PostLoad builds the
        // same list for a stock *_Props / *_Resources asset).
        const int32_t Count = static_cast<int32_t>(Slots.size());
        RawArray& Compiled = At<RawArray>(Modifier, Layout::ProcMod::CompiledPlacements);
        Compiled.Data = static_cast<uint8_t*>((*GMalloc)->Realloc(nullptr, static_cast<SIZE_T>(Count) * Layout::PlacementApply::Size));
        Compiled.Num  = 0;
        Compiled.Max  = Count;

        uint32_t Mask = 0;
        for (int Slot : Slots)
        {
            const std::wstring& Path = PlacementTable[Slot].Def->Asset;
            UObject* Asset = UObjectGlobals::StaticFindObject<UObject*>(nullptr, nullptr, Path.c_str());
            if (!Asset)
            {
                Warn(L"  {}: {} NOT LOADED, skipped\n", Name, Path);
                continue;
            }
            uint8_t* Apply = Compiled.Data + static_cast<size_t>(Compiled.Num++) * Layout::PlacementApply::Size;
            At<UObject*>(Apply, Layout::PlacementApply::PlacementType) = Asset;
            At<void*>(Apply, Layout::PlacementApply::DensityFn)        = reinterpret_cast<void*>(PlacementFn(Slot));
            Mask |= 1u << At<uint8_t>(Asset, Layout::Placement::Group);
        }
        At<uint32_t>(Modifier, Layout::ProcMod::PlacementMask) = Mask;
        At<void*>(Modifier, Layout::ProcMod::EntryFn)          = reinterpret_cast<void*>(NothingFn());
        Info(L"  {}: {} of {} placements\n", Name, Compiled.Num, Count);
        return Compiled.Num > 0 ? Modifier : nullptr;
    }

    void ClearLayer(uint8_t* Layer)
    {
        At<RawArray>(Layer, Layout::BiomeLayer::ObjectPlacementModifiers).Num = 0; // props, resources, POIs, puzzles
        At<RawArray>(Layer, Layout::BiomeLayer::BoundedModifiers).Num         = 0; // cave tunnels etc.
        At<UObject*>(Layer, Layout::BiomeLayer::SharedBoundedModifiers)       = nullptr;
    }

    bool IsTemplateOrDefault(UObject* Object)
    {
        return Object->HasAnyFlags(static_cast<EObjectFlags>(RF_ClassDefaultObject | RF_ArchetypeObject));
    }

    bool IsTransient(UObject* Object)
    {
        return Object->HasAnyFlags(RF_Transient);
    }
}
