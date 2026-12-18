/*
 * YLib/Advanced/Native.hpp - low-level helpers the library is built on. Public for advanced mods.
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace YLib::Native
{
    uintptr_t ExeBase();             // where Astro-Win64-Shipping.exe is loaded
    uint32_t  ExeTimeDateStamp();    // identifies the game build
    bool      IsInsideExe(const void* Address);

    // Address of a native function (ExeBase + Rva), or nullptr if its first bytes are not Prologue
    // (a different game build): then skip the step instead of calling garbage.
    void* Checked(uintptr_t Rva, const uint8_t* Prologue, size_t Size);
    template<size_t N>
    void* Checked(uintptr_t Rva, const uint8_t (&Prologue)[N]) { return Checked(Rva, Prologue, N); }

    // A field at a byte offset.
    template<typename T>
    T& At(void* Base, int Offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(Base) + Offset); }

    // Memory layout of any TArray<T> with the default allocator.
    struct RawArray
    {
        uint8_t* Data;
        int32_t  Num;
        int32_t  Max;
    };

    // TArray::AddUninitialized: room for one more element, grown through the game's allocator (GMalloc)
    // so the engine can free it later. Only for bitwise-relocatable element types (pointers, FName, TArray, ...).
    uint8_t* AddUninitialized(RawArray& Array, int32_t ElementSize);
    void     AppendPointer(RawArray& Array, void* Item);
    bool     AddUniquePointer(RawArray& Array, void* Item); // false if it was already there

    // Writes a pointer into read-only memory (a vtable slot).
    bool WritePointer(void** Slot, void* Value);
}
