/*
 * RegionNames.cpp - "Region - <name>" on the HUD.
 *
 * The text comes from /Game/Globals/PlanetDisplayNameDatabase (UAstroPlanetDisplayNameDatabase):
 *   PlanetToBiomeNameMap : TMap<EPlanetIdentifier, { BiomeToDisplayNames : TMap<FName, FText>, ... }>
 * keyed by FSurfaceBiome.Name / FUndergroundBiome.Name. A missing key shows "NO ENTRY FOUND".
 *
 * The maps are read and written directly with the UE 4.27 TMap/TSet layout (verified against a crash dump).
 * UE4SS's generic FScriptMap was tried first: wrong value offset for the enum key (crash), then a hang inside
 * the property hash callbacks. Lookups here are a plain scan; the insert computes the FName hash itself after
 * checking the formula against every hash slot already stored in the map.
 */
#include "Engine.hpp"

#include <Unreal/UObjectGlobals.hpp>
#include <Unreal/FField.hpp>
#include <Unreal/FProperty.hpp>
#include <Unreal/FText.hpp>
#include <Unreal/FMemory.hpp>

#include <Windows.h>
#include <cstring>

using namespace RC;
using namespace RC::Unreal;

namespace YLib::Internal
{
    static const wchar_t* DatabasePath = STR("/Game/Globals/PlanetDisplayNameDatabase.PlanetDisplayNameDatabase");

    // ---- UE 4.27 TSet / TMap (0x50, default allocators) --------------------------------------------------
    //   +0x00 TSparseArray: Data* (TSetElement[]), Num, Max, TBitArray AllocationFlags (Inline[4], Secondary*,
    //         NumBits, MaxBits), FirstFreeIndex, NumFreeIndices
    //   +0x38 Hash: int32 Inline (+pad), +0x40 int32* Secondary, +0x48 HashSize
    // TSetElement<TPair<K,V>> = { K; V (aligned); int32 HashNextId; int32 HashIndex }.
    // A free sparse slot holds { int32 PrevFreeIndex; int32 NextFreeIndex } instead.
    struct RawSet
    {
        uint8_t*  Data;          int32_t Num;     int32_t Max;
        uint32_t  BitsInline[4];
        uint32_t* BitsSecondary; int32_t NumBits; int32_t MaxBits;
        int32_t   FirstFreeIndex; int32_t NumFreeIndices;
        int32_t   HashInline;    int32_t Pad;
        int32_t*  HashSecondary;
        int32_t   HashSize;
    };
    static_assert(sizeof(RawSet) == 0x50, "TSet layout");

    // PlanetToBiomeNameMap element: uint8 EPlanetIdentifier, value struct at +8 (BiomeToDisplayNames first), 0xB0 per element
    constexpr int32_t PlanetElementSize = 0xB0, PlanetValueOffset = 0x08;
    // BiomeToDisplayNames element: FName +0, FText +8 (0x18), HashNextId +0x20, HashIndex +0x24
    constexpr int32_t BiomeElementSize = 0x28, BiomeValueOffset = 0x08, BiomeHashNextId = 0x20, BiomeHashIndex = 0x24;

    static uint32_t* Bits(RawSet& S)                    { return S.BitsSecondary ? S.BitsSecondary : S.BitsInline; }
    static bool      IsAllocated(RawSet& S, int32_t i)  { return i < S.NumBits && (Bits(S)[i >> 5] >> (i & 31)) & 1u; }
    static int32_t*  Hash(RawSet& S)                    { return S.HashSize > 1 ? S.HashSecondary : &S.HashInline; }
    static uint8_t*  Element(RawSet& S, int32_t i, int32_t Size) { return S.Data + static_cast<size_t>(i) * Size; }

    static bool LooksLikeSet(const RawSet& S)
    {
        const int32_t H = S.HashSize;
        const bool HashOk = (H == 0 && S.Num == 0) || (H > 0 && H <= (1 << 16) && (H & (H - 1)) == 0 && (H == 1 || S.HashSecondary));
        return HashOk && S.Num >= 0 && S.Num <= S.Max && S.Max < (1 << 16) && S.NumBits <= S.MaxBits && S.NumBits >= S.Num;
    }

    // UE 4.23+: GetTypeHash(FName) = hash of the name-pool handle + Number, handle = { Block = Id >> 16, Offset = Id & 0xFFFF }:
    //   (Block << 19) + Block + (Offset << 16) + Offset + (Offset >> 4)
    static uint32_t NameHash(const void* Name)
    {
        const uint32_t* N = static_cast<const uint32_t*>(Name);
        const uint32_t Block = N[0] >> 16, Offset = N[0] & 0xFFFF;
        return (Block << 19) + Block + (Offset << 16) + Offset + (Offset >> 4) + N[1];
    }

    static int32_t FindName(RawSet& Map, const FName& Key)
    {
        for (int32_t i = 0; i < Map.NumBits; ++i)
        {
            if (IsAllocated(Map, i) && std::memcmp(Element(Map, i, BiomeElementSize), &Key, sizeof(FName)) == 0) return i;
        }
        return -1;
    }

    // True if every existing element's stored HashIndex matches NameHash: proves the formula.
    static bool HashFormulaMatches(RawSet& Map)
    {
        for (int32_t i = 0; i < Map.NumBits; ++i)
        {
            if (!IsAllocated(Map, i)) continue;
            uint8_t* E = Element(Map, i, BiomeElementSize);
            if (static_cast<int32_t>(NameHash(E) & (Map.HashSize - 1)) != At<int32_t>(E, BiomeHashIndex)) return false;
        }
        return true;
    }

    // Inserts Key -> Text into a TMap<FName, FText> that doesn't contain Key yet.
    static bool InsertName(RawSet& Map, const FName& Key, const FText& Text)
    {
        if (Map.HashSize < 1 || !HashFormulaMatches(Map))
        {
            Error(L"region names: FName hash formula does not match (game updated?), not inserting\n");
            return false;
        }

        // 1. a sparse-array slot: reuse a free one, or append
        int32_t Index;
        if (Map.NumFreeIndices > 0)
        {
            Index = Map.FirstFreeIndex;
            const int32_t Next = At<int32_t>(Element(Map, Index, BiomeElementSize), 4); // NextFreeIndex
            Map.FirstFreeIndex = Next;
            if (Next >= 0) At<int32_t>(Element(Map, Next, BiomeElementSize), 0) = -1;  // its PrevFreeIndex
            --Map.NumFreeIndices;
        }
        else
        {
            if (Map.NumBits >= Map.MaxBits)
            {
                Error(L"region names: allocation bit array is full, not inserting\n");
                return false;
            }
            Index = Map.NumBits;
            if (Index >= Map.Max)
            {
                const int32_t NewMax = Map.Max + 4;
                Map.Data = static_cast<uint8_t*>((*GMalloc)->Realloc(Map.Data, static_cast<SIZE_T>(NewMax) * BiomeElementSize));
                Map.Max  = NewMax;
            }
            ++Map.NumBits;
        }
        Bits(Map)[Index >> 5] |= 1u << (Index & 31);
        ++Map.Num;

        // 2. the pair. FText = { ITextData*, FReferenceController*, uint32 Flags, pad }: the map keeps its own
        //    reference, so bump the thread-safe SharedReferenceCount (controller +8).
        uint8_t* E = Element(Map, Index, BiomeElementSize);
        std::memset(E, 0, BiomeElementSize);
        std::memcpy(E, &Key, sizeof(FName));
        std::memcpy(E + BiomeValueOffset, &Text, 0x18);
        if (Text.SharedRefCollector) InterlockedIncrement(reinterpret_cast<volatile LONG*>(static_cast<uint8_t*>(Text.SharedRefCollector) + 8));

        // 3. link into the hash bucket
        const int32_t Bucket = static_cast<int32_t>(NameHash(&Key) & (Map.HashSize - 1));
        At<int32_t>(E, BiomeHashIndex)  = Bucket;
        At<int32_t>(E, BiomeHashNextId) = Hash(Map)[Bucket];
        Hash(Map)[Bucket] = Index;
        return true;
    }

    // Adds Key -> Text to every planet entry that already lists TemplateKey. False = database not loaded yet.
    static bool AddRegionName(const std::wstring& Key, const wchar_t* TemplateKey, const std::wstring& Text)
    {
        UObject* Database = UObjectGlobals::StaticFindObject<UObject*>(nullptr, nullptr, DatabasePath);
        if (!Database) return false;

        // Reflection only tells where the map lives.
        FProperty* PlanetMapProp = Database->GetPropertyByNameInChain(STR("PlanetToBiomeNameMap"));
        if (!PlanetMapProp)
        {
            Error(L"region names: PlanetToBiomeNameMap not found, skipped\n");
            return true; // don't retry
        }
        auto& Planets = *reinterpret_cast<RawSet*>(reinterpret_cast<uint8_t*>(Database) + PlanetMapProp->GetOffset_Internal());
        if (!LooksLikeSet(Planets))
        {
            Error(L"region names: PlanetToBiomeNameMap does not look like a TMap, skipped\n");
            return true;
        }

        const FName KeyName(Key.c_str(), FNAME_Add);
        const FName Template(TemplateKey, FNAME_Add);
        const FText Value(Text.c_str());
        int Added = 0;
        for (int32_t i = 0; i < Planets.NumBits; ++i)
        {
            if (!IsAllocated(Planets, i)) continue;
            auto& Biomes = *reinterpret_cast<RawSet*>(Element(Planets, i, PlanetElementSize) + PlanetValueOffset);
            if (!LooksLikeSet(Biomes) || FindName(Biomes, Template) < 0) continue; // not the template's planet
            if (FindName(Biomes, KeyName) >= 0) { ++Added; continue; }               // already there
            if (InsertName(Biomes, KeyName, Value)) ++Added;
        }
        Info(L"region name {} -> \"{}\" set on {} planet(s)\n", Key, Text, Added);
        return true;
    }

    // ---- queue ------------------------------------------------------------------------------------------------
    struct PendingName { std::wstring Key; const wchar_t* TemplateKey; std::wstring Text; bool Done = false; };
    static std::vector<PendingName> Names;
    static int RetryTicks = 0;

    void QueueRegionName(const std::wstring& Key, const wchar_t* TemplateKey, const std::wstring& Text)
    {
        if (Key.empty() || Text.empty()) return;
        Names.push_back({Key, TemplateKey, Text});
    }

    void RequeueRegionNames()
    {
        for (PendingName& N : Names) N.Done = false;
        RetryTicks = 1000; // try at the next tick
    }

    void RetryRegionNames()
    {
        if (++RetryTicks < 120) return; // about every 2 s of voxel ticks
        RetryTicks = 0;
        for (PendingName& N : Names)
        {
            if (N.Done) continue;
            if (!AddRegionName(N.Key, N.TemplateKey, N.Text)) return; // database not loaded yet
            N.Done = true;
        }
    }
}
