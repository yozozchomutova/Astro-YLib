/*
 * YLib/Mod.hpp - the shortest way to make a UE4SS C++ mod with YLib.
 *
 *     class MyMod : public YLib::Mod
 *     {
 *     public:
 *         MyMod() : Mod(L"MyMod", L"1.0.0", L"Me") {}
 *         void Setup() override { YLib::Planet& P = YLib::AddPlanet(L"Mine"); ... }
 *     };
 *     YLIB_MOD(MyMod)
 *
 * Setup() runs once, when Unreal is ready; YLib::Start() is called right after it.
 * You can also derive from RC::CppUserModBase yourself and call YLib::Start() in on_unreal_init.
 */
#pragma once

#include "Planet.hpp"

#include <Mod/CppUserModBase.hpp>

namespace YLib
{
    class Mod : public RC::CppUserModBase
    {
    public:
        Mod(const wchar_t* Name, const wchar_t* Version, const wchar_t* Author, const wchar_t* Description = L"")
        {
            ModName        = Name;
            ModVersion     = Version;
            ModAuthors     = Author;
            ModDescription = Description;
        }

        ~Mod() override { YLib::Stop(); }

        auto on_unreal_init() -> void override
        {
            Setup();
            YLib::Start(ModName.c_str());
        }

    protected:
        // Register your planets (AddPlanet) and stock changes (Stock::AddPlacement) here.
        virtual void Setup() = 0;
    };
}

// Exports the two functions UE4SS looks for in a C++ mod DLL.
#define YLIB_MOD(ModClass)                                                                         \
    extern "C" {                                                                                   \
    __declspec(dllexport) RC::CppUserModBase* start_mod() { return new ModClass(); }               \
    __declspec(dllexport) void uninstall_mod(RC::CppUserModBase* Instance) { delete Instance; }    \
    }
