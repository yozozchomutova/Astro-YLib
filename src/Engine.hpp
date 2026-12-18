/*
 * Engine.hpp - small engine helpers shared by Builder.cpp, Stock.cpp and Spawner.cpp. Not public.
 */
#pragma once

#include "Internal.hpp"

#include <Unreal/UObject.hpp>
#include <Unreal/NameTypes.hpp>

#include <string>
#include <vector>

namespace YLib::Internal
{
    using Native::At;
    using Native::RawArray;
    using RC::Unreal::FName;

    // Index of the first element of a TArray<Struct> whose FName at NameOffset is Name, or -1.
    int32_t FindByName(RawArray& Array, int32_t ElementSize, int32_t NameOffset, const FName& Name);

    // Appends a deep copy of element TemplateIndex to the TArray<Struct> property PropertyName of Owner
    // (the struct's own TArrays get their own memory). Checks the property offset and element size first.
    uint8_t* AppendCopyOfElement(UObject* Owner, const wchar_t* PropertyName, int32_t ExpectedOffset,
                                 int32_t ExpectedElementSize, int32_t TemplateIndex);

    // A new, empty UProceduralModifier owned by Outer (it lives as long as Outer).
    UObject* NewModifier(UObject* Outer, const std::wstring& Name);

    // A UProceduralModifier that only places objects: m_compiledPlacements = { ObjPl asset, density fn } per
    // placement slot. Returns nullptr if Slots is empty or no asset is loaded.
    UObject* NewPlacementModifier(UObject* Outer, const std::wstring& Name, const std::vector<int>& Slots);

    // Removes every placement / bounded modifier of a layer (surface or subterranean, both start with FBiomeLayer).
    void ClearLayer(uint8_t* Layer);

    bool IsTemplateOrDefault(UObject* Object);
    bool IsTransient(UObject* Object);
}
