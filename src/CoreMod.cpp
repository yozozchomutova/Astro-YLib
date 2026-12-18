/*
 * CoreMod.cpp - the UE4SS C++ mod that is the Astro-YLib core (ue4ss/Mods/AstroYLib/dlls/main.dll).
 *
 * When Unreal is ready it loads the planet mods (Api.cpp), then builds the tables and installs the one
 * hook (Hook.cpp). Everything that depends on the game build lives in this DLL only.
 */
#include "Internal.hpp"

#include <Mod/CppUserModBase.hpp>

namespace YLib::Internal
{
    class CoreMod : public RC::CppUserModBase
    {
    public:
        CoreMod()
        {
            ModName        = STR("AstroYLib");
            ModVersion     = YLIB_VERSION;
            ModAuthors     = STR("Yzch");
            ModDescription = STR("Astro-YLib core: loads planet mods from Mods/<Mod>/ylib/ and builds their planets");
        }

        ~CoreMod() override { Stop(); }

        auto on_unreal_init() -> void override
        {
            LoadPlanetMods();
            Start();
        }
    };
}

extern "C"
{
    __declspec(dllexport) RC::CppUserModBase* start_mod() { return new YLib::Internal::CoreMod(); }
    __declspec(dllexport) void uninstall_mod(RC::CppUserModBase* Instance) { delete Instance; }
}
