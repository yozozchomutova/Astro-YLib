/*
 * Api.cpp - the C interface planet mods talk to (YLibApi.h), and loading the planet mods.
 *
 * Planet mods live in ue4ss/Mods/<ModName>/ylib/*.dll. UE4SS itself ignores those folders (they have no
 * dlls/ or scripts/); the core loads every DLL there unless the mod is switched off with a disabled.txt
 * in its folder or "<ModName> : 0" in mods.txt.
 *
 * Every description is copied into the core's own YLib::Planet structs. Fields a mod's (older) header
 * did not have are left at their defaults: the Size field of each struct says which ones it has.
 */
#include "Internal.hpp"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <set>
#include <unordered_set>

namespace YLib::Internal
{
    namespace fs = std::filesystem;

    // ---- registration context -------------------------------------------------------------------------------
    static std::wstring CurrentMod;      // folder name of the mod inside YLib_Register
    static bool         Registering = false;

    static void ModLog(RC::LogLevel::LogLevel Level, const std::wstring& Mod, const std::wstring& Text)
    {
        switch (Level)
        {
        case RC::LogLevel::Warning: RC::Output::send<RC::LogLevel::Warning>(L"[YLib:{}] {}", Mod, Text); break;
        case RC::LogLevel::Error:   RC::Output::send<RC::LogLevel::Error>(L"[YLib:{}] {}", Mod, Text); break;
        default:                    RC::Output::send<RC::LogLevel::Normal>(L"[YLib:{}] {}", Mod, Text); break;
        }
    }

    // ---- reading descriptions ------------------------------------------------------------------------------------
    // true if a struct of D->Size bytes contains Field
#define YLIB_HAS(D, Field) ((D)->Size >= offsetof(std::remove_pointer_t<decltype(D)>, Field) + sizeof((D)->Field))

    static std::wstring Str(const wchar_t* S) { return S ? std::wstring(S) : std::wstring(); }

    static bool IsSet(const YLibColor& C) { return !std::isnan(C.R); }
    static LinearColor Color(const YLibColor& C) { return {C.R, C.G, C.B, C.A}; }
    static std::optional<LinearColor> OptColor(const YLibColor& C) { return IsSet(C) ? std::optional(Color(C)) : std::nullopt; }
    static std::optional<float> OptFloat(float V) { return std::isnan(V) ? std::nullopt : std::optional(V); }

    // C function pointers -> the same functions with C++ types (`const Point&` is passed as a pointer).
    template<typename To, typename From>
    static To Fn(From F) { return reinterpret_cast<To>(F); }

    static_assert(sizeof(Point) == sizeof(YLibPoint) && offsetof(Point, Seed) == offsetof(YLibPoint, Seed), "Point layout");
    static_assert(sizeof(CaveSample) == sizeof(YLibCaveSample), "CaveSample layout");

    static bool ReadPlacement(const YLibPlacementDesc* D, Placement& Out)
    {
        if (!D || !YLIB_HAS(D, Custom)) return false;
        Out.Asset     = ResolveAsset(Str(D->Asset));
        Out.PatchSize = D->PatchSize;
        Out.Threshold = D->Threshold;
        Out.Density   = D->Density;
        Out.Custom    = Fn<DensityFunction>(D->Custom);
        return !Out.Asset.empty();
    }

    static void ReadPlacements(const YLibPlacementDesc* const* List, uint32_t Count, std::vector<Placement>& Out)
    {
        for (uint32_t i = 0; List && i < Count; ++i)
        {
            Placement P;
            if (ReadPlacement(List[i], P)) Out.push_back(std::move(P));
            else ModLog(RC::LogLevel::Warning, CurrentMod, L"a placement without asset (or from a broken header) was skipped\n");
        }
    }

    static void ReadColors(const YLibNamedColor* List, uint32_t Count, std::vector<NamedColor>& Out)
    {
        for (uint32_t i = 0; List && i < Count; ++i) Out.push_back({Str(List[i].Name), Color(List[i].Value)});
    }

    static void ReadCaves(const YLibCaveDesc* D, CaveSettings& C)
    {
        if (!D || !YLIB_HAS(D, PlacementCount)) return; // keep the defaults
        C.Name            = Str(D->Name);
        if (D->RegionName && *D->RegionName) C.RegionName = D->RegionName;
        C.Shape           = Fn<CaveFunction>(D->Shape);
        C.CavernSize      = D->CavernSize;
        C.CavernThreshold = D->CavernThreshold;
        C.TunnelSize      = D->TunnelSize;
        C.TunnelWidth     = D->TunnelWidth;
        C.RoofThickness   = D->RoofThickness;
        C.SolidCoreRadius = D->SolidCoreRadius;
        C.EntranceCount   = D->EntranceCount;
        C.EntranceRadius  = D->EntranceRadius;
        C.EntranceTop     = D->EntranceTop;
        C.EntranceDepth   = D->EntranceDepth;
        C.EntranceSlope   = D->EntranceSlope;
        C.ChamberRadius   = D->ChamberRadius;
        ReadColors(D->Colors, D->ColorCount, C.Colors);
        ReadPlacements(D->Placements, D->PlacementCount, C.Placements);
    }

    static std::wstring ClassName(const wchar_t* S)
    {
        const std::wstring Name = Str(S);
        return Name.empty() ? Name : ResolveAsset(Name);
    }

    static void ReadSky(const YLibSkyDesc* D, SkySettings& S)
    {
        if (!D || !YLIB_HAS(D, AuroraCount)) return; // the template's sky
        S.DaytimeSkyColor        = OptColor(D->DaytimeSkyColor);
        S.NightSkyColor          = OptColor(D->NightSkyColor);
        S.FogColorCeiling        = OptColor(D->FogColorCeiling);
        S.FogColorFloor          = OptColor(D->FogColorFloor);
        S.FogColorNightCeiling   = OptColor(D->FogColorNightCeiling);
        S.FogColorNightFloor     = OptColor(D->FogColorNightFloor);
        S.FogColorUnderground    = OptColor(D->FogColorUnderground);
        S.FogSunHaloColor        = OptColor(D->FogSunHaloColor);
        S.FogAtmosphereHeight    = OptFloat(D->FogAtmosphereHeight);
        S.FogAtmosphereThickness = OptFloat(D->FogAtmosphereThickness);
        S.FogFalloff             = OptFloat(D->FogFalloff);
        S.FogMaxOpacity          = OptFloat(D->FogMaxOpacity);
        S.FogSunHaloIntensity    = OptFloat(D->FogSunHaloIntensity);
        S.NightSkyIntensity      = OptFloat(D->NightSkyIntensity);
        S.Clouds                 = ClassName(D->Clouds);
        S.ProxyClouds            = ClassName(D->ProxyClouds);
        S.CloudColor             = OptColor(D->CloudColor);
        S.AuroraClass            = ClassName(D->AuroraClass);
        for (uint32_t i = 0; D->Auroras && i < D->AuroraCount; ++i)
        {
            const YLibAurora& A = D->Auroras[i];
            S.Auroras.push_back({A.Pitch, A.Yaw, Color(A.Primary), Color(A.Secondary)});
        }
    }

    // Every biome / cave name must be unique over all mods: they are object and region-name keys.
    static std::unordered_set<std::wstring> UsedNames;

    // ---- the API functions ----------------------------------------------------------------------------------------
    static int32_t ApiAddPlanet(const YLibPlanetDesc* D)
    {
        if (!Registering) return 0;
        if (!D || !YLIB_HAS(D, KeepGlobalActorCount))
        {
            ModLog(RC::LogLevel::Error, CurrentMod, L"AddPlanet: description too small (broken or very old header), refused\n");
            return 0;
        }

        Planet P;
        P.Name          = Str(D->Name);
        P.Seed          = D->Seed;
        P.Template      = static_cast<PlanetTemplate>(D->Template);
        P.Radius        = D->Radius;
        P.TopsoilDepth  = D->TopsoilDepth;
        P.WorldSize     = D->WorldSize;
        P.OrbitDistance = D->OrbitDistance;
        P.OrbitAngle    = D->OrbitAngle;
        P.Slot          = D->Slot;
        P.LowestGround  = D->LowestGround;
        P.HighestGround = D->HighestGround;

        if (!TemplateOf(P.Template))
        {
            ModLog(RC::LogLevel::Error, CurrentMod, P.Name + L": unknown planet template (a newer core may know it), refused\n");
            return 0;
        }

        for (uint32_t i = 0; D->Biomes && i < D->BiomeCount; ++i)
        {
            const YLibBiomeDesc* B = D->Biomes[i];
            if (!B || !YLIB_HAS(B, PlacementCount)) continue;
            Biome& Out = P.AddBiome(Str(B->Name), Str(B->RegionName));
            Out.Weight    = Fn<WeightFunction>(B->Weight);
            Out.Height    = Fn<HeightFunction>(B->Height);
            Out.PickColor = Fn<ColorFunction>(B->PickColor);
            ReadColors(B->Colors, B->ColorCount, Out.Colors);
            ReadPlacements(B->Placements, B->PlacementCount, Out.Placements);
        }
        ReadCaves(D->Caves, P.Caves);
        ReadSky(D->Sky, P.Sky);

        P.KeepGlobalActors.clear();
        for (uint32_t i = 0; D->KeepGlobalActors && i < D->KeepGlobalActorCount; ++i)
        {
            if (D->KeepGlobalActors[i]) P.KeepGlobalActors.push_back(D->KeepGlobalActors[i]);
        }

        // names: unique over all mods
        if (P.Caves.Name.empty()) P.Caves.Name = Sanitized(P.Name) + L"_Caves";
        std::vector<std::wstring> Names{P.Caves.Name};
        for (const Biome& B : P.Biomes) Names.push_back(B.Name);
        for (const std::wstring& N : Names)
        {
            if (N.empty() || UsedNames.count(N) || std::count(Names.begin(), Names.end(), N) > 1)
            {
                ModLog(RC::LogLevel::Error, CurrentMod, P.Name + L": biome name '" + N +
                       L"' is empty or already used (prefix your biome names with your planet name), refused\n");
                return 0;
            }
        }
        UsedNames.insert(Names.begin(), Names.end());

        ModLog(RC::LogLevel::Normal, CurrentMod, L"planet " + P.Name + L": " + std::to_wstring(P.Biomes.size()) + L" biome(s)\n");
        PlanetDefs.push_back({std::move(P), CurrentMod});
        return 1;
    }

    static int32_t ApiAddStockPlacement(int32_t Planet, const wchar_t* Biome, const YLibPlacementDesc* What)
    {
        if (!Registering) return 0;
        StockRequest R;
        R.Planet = static_cast<StockPlanet>(Planet);
        R.Owner  = Sanitized(CurrentMod);
        R.Biome  = Str(Biome);
        if (!StockComponentName(R.Planet) || R.Biome.empty() || !ReadPlacement(What, R.What))
        {
            ModLog(RC::LogLevel::Error, CurrentMod, L"AddStockPlacement: unknown planet, empty biome or no asset, refused\n");
            return 0;
        }
        StockRequests.push_back(std::move(R));
        return 1;
    }

    static void ApiLog(int32_t Level, const wchar_t* Text)
    {
        const RC::LogLevel::LogLevel L = Level == YLIB_LOG_ERROR   ? RC::LogLevel::Error
                                       : Level == YLIB_LOG_WARNING ? RC::LogLevel::Warning
                                                                   : RC::LogLevel::Normal;
        ModLog(L, CurrentMod, Str(Text));
    }

    // ---- loading the planet mods -------------------------------------------------------------------------------------
    static fs::path CoreModsDirectory()
    {
        HMODULE Self = nullptr;
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&CoreModsDirectory), &Self);
        wchar_t Buffer[MAX_PATH * 4]{};
        GetModuleFileNameW(Self, Buffer, static_cast<DWORD>(std::size(Buffer)));
        return fs::path(Buffer).parent_path().parent_path().parent_path(); // Mods/AstroYLib/dlls/main.dll -> Mods
    }

    // Mods switched off with "<Name> : 0" in mods.txt.
    static std::set<std::wstring> DisabledInModsTxt(const fs::path& ModsDir)
    {
        std::set<std::wstring> Off;
        std::wifstream File(ModsDir / L"mods.txt");
        std::wstring Line;
        while (std::getline(File, Line))
        {
            const size_t Colon = Line.find(L':');
            if (Colon == std::wstring::npos || Line.rfind(L";", 0) == 0) continue;
            auto Trim = [](std::wstring S) {
                S.erase(0, S.find_first_not_of(L" \t\r"));
                S.erase(S.find_last_not_of(L" \t\r") + 1);
                return S;
            };
            if (Trim(Line.substr(Colon + 1)) == L"0") Off.insert(Trim(Line.substr(0, Colon)));
        }
        return Off;
    }

    static void LoadPlanetMod(const fs::path& Dll, const std::wstring& Mod)
    {
        HMODULE Module = LoadLibraryExW(Dll.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!Module)
        {
            ModLog(RC::LogLevel::Error, Mod, L"could not load " + Dll.filename().wstring() + L" (error " + std::to_wstring(GetLastError()) + L")\n");
            return;
        }
        auto Register = reinterpret_cast<YLibRegisterFn>(GetProcAddress(Module, YLIB_REGISTER_SYMBOL));
        if (!Register)
        {
            ModLog(RC::LogLevel::Warning, Mod, Dll.filename().wstring() + L" has no YLib_Register, not a planet mod\n");
            FreeLibrary(Module);
            return;
        }

        static YLibApi Api{};
        Api.Size              = sizeof(YLibApi);
        Api.ApiVersion        = YLIB_API_VERSION;
        Api.CoreVersion       = YLIB_VERSION;
        Api.AddPlanet         = &ApiAddPlanet;
        Api.AddStockPlacement = &ApiAddStockPlacement;
        Api.Log               = &ApiLog;

        CurrentMod  = Mod;
        Api.ModName = CurrentMod.c_str();
        Registering = true;
        const int32_t Ok = Register(&Api);
        Registering = false;
        ModLog(Ok ? RC::LogLevel::Normal : RC::LogLevel::Warning, Mod,
               Dll.filename().wstring() + (Ok ? L" registered\n" : L" registered with errors (see above)\n"));
        // Never unloaded: the engine calls its terrain functions for the rest of the session.
    }

    void LoadPlanetMods()
    {
        const fs::path ModsDir = CoreModsDirectory();
        const auto     Off     = DisabledInModsTxt(ModsDir);

        std::error_code Ec;
        std::vector<fs::path> ModDirs;
        for (const auto& E : fs::directory_iterator(ModsDir, Ec))
        {
            if (E.is_directory(Ec) && fs::is_directory(E.path() / L"ylib", Ec)) ModDirs.push_back(E.path());
        }
        std::sort(ModDirs.begin(), ModDirs.end()); // same order every run

        int Loaded = 0;
        for (const fs::path& Dir : ModDirs)
        {
            const std::wstring Mod = Dir.filename().wstring();
            if (Off.count(Mod) || fs::exists(Dir / L"disabled.txt", Ec))
            {
                Info(L"{} is disabled, skipped\n", Mod);
                continue;
            }
            std::vector<fs::path> Dlls;
            for (const auto& F : fs::directory_iterator(Dir / L"ylib", Ec))
            {
                if (F.is_regular_file(Ec) && _wcsicmp(F.path().extension().c_str(), L".dll") == 0) Dlls.push_back(F.path());
            }
            std::sort(Dlls.begin(), Dlls.end());
            for (const fs::path& Dll : Dlls)
            {
                LoadPlanetMod(Dll, Mod);
                ++Loaded;
            }
        }
        Info(L"{} planet mod DLL(s) found in {}\n", Loaded, ModsDir.wstring());
    }
}
