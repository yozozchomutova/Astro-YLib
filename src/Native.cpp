/*
 * Native.cpp - see YLib/Advanced/Native.hpp.
 */
#include <YLib/Advanced/Native.hpp>

#include <Unreal/FMemory.hpp>

#include <Windows.h>
#include <cstring>

namespace YLib::Native
{
    uintptr_t ExeBase()
    {
        return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    }

    static const IMAGE_NT_HEADERS64* NtHeaders()
    {
        const auto* Dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(ExeBase());
        return reinterpret_cast<const IMAGE_NT_HEADERS64*>(ExeBase() + Dos->e_lfanew);
    }

    uint32_t ExeTimeDateStamp() { return NtHeaders()->FileHeader.TimeDateStamp; }

    bool IsInsideExe(const void* Address)
    {
        const uintptr_t A = reinterpret_cast<uintptr_t>(Address);
        return A >= ExeBase() && A < ExeBase() + NtHeaders()->OptionalHeader.SizeOfImage;
    }

    void* Checked(uintptr_t Rva, const uint8_t* Prologue, size_t Size)
    {
        void* Fn = reinterpret_cast<void*>(ExeBase() + Rva);
        return std::memcmp(Fn, Prologue, Size) == 0 ? Fn : nullptr;
    }

    uint8_t* AddUninitialized(RawArray& Array, int32_t ElementSize)
    {
        if (Array.Num == Array.Max)
        {
            const int32_t NewMax = Array.Max + 4;
            Array.Data = static_cast<uint8_t*>((*RC::Unreal::GMalloc)->Realloc(Array.Data, static_cast<SIZE_T>(NewMax) * ElementSize));
            Array.Max  = NewMax;
        }
        return Array.Data + static_cast<size_t>(Array.Num++) * ElementSize;
    }

    void AppendPointer(RawArray& Array, void* Item)
    {
        *reinterpret_cast<void**>(AddUninitialized(Array, sizeof(void*))) = Item;
    }

    bool AddUniquePointer(RawArray& Array, void* Item)
    {
        for (int32_t i = 0; i < Array.Num; ++i)
        {
            if (reinterpret_cast<void**>(Array.Data)[i] == Item) return false;
        }
        AppendPointer(Array, Item);
        return true;
    }

    bool WritePointer(void** Slot, void* Value)
    {
        DWORD OldProtect;
        if (!VirtualProtect(Slot, sizeof(void*), PAGE_READWRITE, &OldProtect)) return false;
        *Slot = Value;
        VirtualProtect(Slot, sizeof(void*), OldProtect, &OldProtect);
        return true;
    }
}
