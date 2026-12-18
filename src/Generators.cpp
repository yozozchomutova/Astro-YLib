/*
 * Generators.cpp - the native functions the terrain engine calls, and how they reach the mod's
 * simple per-point functions.
 *
 * The engine calls compiled "____ModuleEntryPoint_<Name>[_BiomeWeight|_Height]" functions through
 * UProceduralModifier +0x88 / +0x90 / +0x98 (and FPlacementApply::DensityFn). We put our own there.
 * They get no "which biome" argument, so every biome / planet / placement gets its own instance of a
 * template function (Fn<I> reads table entry I).
 *
 * ABIs (Win64), all 4 voxels ("lanes") at a time:
 *   BiomeWeight / Height:  __m128 Fn(const __m128* DX, const __m128* DY, const __m128* DZ, const void* Ctx)
 *     DX/DY/DZ = unit direction from the planet centre.
 *     Weight: the engine multiplies by CustomGameWeightScalar (1), then remaps with the cutoffs (set to 0..1).
 *             It adds up weight * height over all biomes; equal priorities leave the weights alone.
 *     Height: offset from BaseVolumeRadius, cm.
 *   Entry / placement density:
 *     void Fn(PX, PY, PZ (position), DX, DY, DZ (direction), __m128* Out, const void* Ctx)
 *     Out (zeroed by the caller):
 *       surface layer      (CallEntry_B 0x1441B4B10): density += 2 * clamp(Out[0] * w, -1, 1);  Out[1] = palette index
 *       subterranean layer (CallEntry_A 0x1441B4660): density -= (1 - Out[0]) * w;              Out[1] = palette index
 *       placement density: Out[0] = chance 0..1 per candidate spot (times the layer weight)
 *     density: +1 = rock, -1 = air, 0 = the wall.
 *   Ctx: +0x00 float voxel size, +0x18 -> noise tables, tables +0x19000 = planet seed.
 *
 * Everything here runs on worker threads in parallel and only reads tables that were set up before.
 */
#include "Internal.hpp"

#include <YLib/Noise.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace YLib::Internal
{
    namespace
    {
        struct Lanes
        {
            alignas(16) float V[4];
            explicit Lanes(const __m128* In) { _mm_store_ps(V, _mm_loadu_ps(reinterpret_cast<const float*>(In))); }
            float operator[](int i) const { return V[i]; }
        };

        int32_t ReadSeed(const void* Ctx)
        {
            if (!Ctx) return 0;
            const uint8_t* Tables = *reinterpret_cast<const uint8_t* const*>(static_cast<const uint8_t*>(Ctx) + Layout::Ctx::NoiseTables);
            return Tables ? *reinterpret_cast<const int32_t*>(Tables + Layout::Ctx::TablesToSeed) : 0;
        }

        float VoxelSize(const void* Ctx)
        {
            const float Size = Ctx ? *reinterpret_cast<const float*>(static_cast<const uint8_t*>(Ctx) + Layout::Ctx::VoxelSize) : 0.0f;
            return Size > 1.0f ? Size : 100.0f;
        }

        V3 operator+(V3 A, V3 B) { return {A.X + B.X, A.Y + B.Y, A.Z + B.Z}; }
        V3 operator-(V3 A, V3 B) { return {A.X - B.X, A.Y - B.Y, A.Z - B.Z}; }
        V3 operator*(V3 A, float S) { return {A.X * S, A.Y * S, A.Z * S}; }
        float Dot(V3 A, V3 B) { return A.X * B.X + A.Y * B.Y + A.Z * B.Z; }
        V3 Normalize(V3 A) { return A * (1.0f / std::sqrt(Dot(A, A))); }
        V3 Cross(V3 A, V3 B) { return {A.Y * B.Z - A.Z * B.Y, A.Z * B.X - A.X * B.Z, A.X * B.Y - A.Y * B.X}; }

        Point DirectionOnly(const Point& At) { return Point{At.X, At.Y, At.Z, 0.0f, 0.0f, 0.0f, At.Seed}; }

        // The 4 points of one call.
        struct Points4
        {
            Point P[4];
            V3    Pos[4];
            Points4(const __m128* PX, const __m128* PY, const __m128* PZ,
                    const __m128* DX, const __m128* DY, const __m128* DZ, int32_t Seed)
            {
                const Lanes Px(PX), Py(PY), Pz(PZ), Dx(DX), Dy(DY), Dz(DZ);
                for (int i = 0; i < 4; ++i)
                {
                    P[i]   = Point{Dx[i], Dy[i], Dz[i], Px[i], Py[i], Pz[i], Seed};
                    Pos[i] = V3{Px[i], Py[i], Pz[i]};
                }
            }
        };

        void Store(__m128& Out, const float (&V)[4])
        {
            alignas(16) float A[4] = {V[0], V[1], V[2], V[3]};
            Out = _mm_load_ps(A);
        }
    }

    // ---- biome weights and the ground --------------------------------------------------------------------
    // Raw weights of every biome, divided by their sum (so they add up to 1).
    static void Weights(const PlanetRuntime& P, const Point& At, float* Out)
    {
        const int N = static_cast<int>(P.Biomes.size());
        float Sum = 0.0f;
        for (int i = 0; i < N; ++i)
        {
            const WeightFunction Fn = P.Biomes[i]->Def->Weight;
            float W = Fn ? Fn(At) : 1.0f;
            if (!(W > 0.0f)) W = 0.0f; // also catches NaN
            Out[i] = W;
            Sum += W;
        }
        if (Sum <= 0.0f)
        {
            for (int i = 0; i < N; ++i) Out[i] = i == 0 ? 1.0f : 0.0f;
            return;
        }
        const float Inv = 1.0f / Sum;
        for (int i = 0; i < N; ++i) Out[i] *= Inv;
    }

    static float HeightOf(const BiomeRuntime& B, const Point& At)
    {
        return B.Def->Height ? B.Def->Height(At) : 0.0f;
    }

    // What the engine ends up with: sum of weight * height.
    float GroundHeight(const PlanetRuntime& P, const Point& At)
    {
        const Point Dir = DirectionOnly(At);
        float W[MaxBiomesPerPlanet];
        Weights(P, Dir, W);
        float Sum = 0.0f;
        for (size_t i = 0; i < P.Biomes.size(); ++i)
        {
            if (W[i] > 0.0f) Sum += W[i] * HeightOf(*P.Biomes[i], Dir);
        }
        return Sum;
    }

    static int32_t PaletteOf(const BiomeRuntime& B, const Point& At)
    {
        if (B.Palette.empty()) return B.Planet->FallbackPalette;
        int Index = B.Def->PickColor ? B.Def->PickColor(At) : 0;
        Index = std::clamp(Index, 0, static_cast<int>(B.Palette.size()) - 1);
        return B.Palette[Index];
    }

    static int32_t CavePaletteOf(const PlanetRuntime& P, int Index)
    {
        if (P.CavePalette.empty()) return P.FallbackPalette;
        return P.CavePalette[std::clamp(Index, 0, static_cast<int>(P.CavePalette.size()) - 1)];
    }

    // ---- cave entrances ---------------------------------------------------------------------------------
    void SetupEntrances(PlanetRuntime& P)
    {
        const CaveSettings& C = P.Def->Caves;
        const int Count = static_cast<int>(P.Entrances.size());
        for (int i = 0; i < Count; ++i)
        {
            // Fibonacci sphere: evenly spread directions
            const float Z     = 1.0f - (2.0f * i + 1.0f) / Count;
            const float Ring  = std::sqrt(1.0f - Z * Z);
            const float Angle = 2.39996323f * i;
            const V3 Dir{Ring * std::cos(Angle), Ring * std::sin(Angle), Z};

            // a horizontal direction at that spot, different for each entrance
            const V3 Side1 = Normalize(Cross(Dir, std::fabs(Dir.Z) < 0.9f ? V3{0, 0, 1} : V3{1, 0, 0}));
            const V3 Side2 = Cross(Dir, Side1);
            const V3 Along = Side1 * std::cos(Angle * 1.7f) + Side2 * std::sin(Angle * 1.7f);

            Entrance& E = P.Entrances[i];
            E.A = Dir * (P.BaseRadius + C.EntranceTop) - Along * (C.EntranceTop * C.EntranceSlope);
            const V3 B    = Dir * (P.BaseRadius - C.EntranceDepth) + Along * (C.EntranceDepth * C.EntranceSlope);
            E.AB          = B - E.A;
            E.InvLengthSq = 1.0f / Dot(E.AB, E.AB);
            E.Middle      = E.A + E.AB * 0.5f;
            E.Bound       = std::sqrt(Dot(E.AB, E.AB)) * 0.5f + C.ChamberRadius;
        }
    }

    namespace
    {
        // The few entrances that can matter for one call (4 voxels close together).
        struct NearbyEntrances
        {
            static constexpr int Capacity = 16;
            const Entrance*     Items[Capacity];
            int                 Num = 0;
            const CaveSettings& C;

            NearbyEntrances(const PlanetRuntime& P, const V3* Pos, float Limit) : C(P.Def->Caves)
            {
                if (P.Entrances.empty()) return;
                const float Radius = std::sqrt(Dot(Pos[0], Pos[0]));
                const V3    Span   = Pos[3] - Pos[0];
                const float Slack  = std::sqrt(Dot(Span, Span)) + Limit;
                if (Radius > P.BaseRadius + C.EntranceTop + C.EntranceRadius + Slack) return;
                if (Radius < P.BaseRadius - C.EntranceDepth - C.ChamberRadius - Slack) return;
                for (const Entrance& E : P.Entrances)
                {
                    const V3 M = Pos[0] - E.Middle;
                    const float Reach = E.Bound + Slack;
                    if (Dot(M, M) <= Reach * Reach && Num < Capacity) Items[Num++] = &E;
                }
            }

            // Distance (cm) from Pos to the wall of the nearest entrance: < 0 = inside the tunnel.
            float Distance(V3 Pos, float Limit) const
            {
                float Best = Limit;
                for (int i = 0; i < Num; ++i)
                {
                    const Entrance& E = *Items[i];
                    const V3 AP = Pos - E.A;
                    const float T = std::clamp(Dot(AP, E.AB) * E.InvLengthSq, 0.0f, 1.0f);
                    const V3 ToAxis = AP - E.AB * T;
                    Best = std::min(Best, std::sqrt(Dot(ToAxis, ToAxis)) - C.EntranceRadius);
                    const V3 ToEnd = AP - E.AB;
                    Best = std::min(Best, std::sqrt(Dot(ToEnd, ToEnd)) - C.ChamberRadius);
                }
                return Best;
            }
        };
    }

    // ---- the functions -----------------------------------------------------------------------------------------
    template<int I>
    static __m128 BiomeWeight(const __m128* X, const __m128* Y, const __m128* Z, const void* Ctx)
    {
        const BiomeRuntime& B = BiomeTable[I];
        if (!B.Planet) return _mm_setzero_ps();
        const Lanes Dx(X), Dy(Y), Dz(Z);
        const int32_t Seed = ReadSeed(Ctx);
        float Out[4];
        for (int i = 0; i < 4; ++i)
        {
            float W[MaxBiomesPerPlanet];
            Weights(*B.Planet, Point{Dx[i], Dy[i], Dz[i], 0.0f, 0.0f, 0.0f, Seed}, W);
            Out[i] = W[B.Index];
        }
        __m128 R;
        Store(R, Out);
        return R;
    }

    template<int I>
    static __m128 BiomeHeight(const __m128* X, const __m128* Y, const __m128* Z, const void* Ctx)
    {
        const BiomeRuntime& B = BiomeTable[I];
        if (!B.Planet) return _mm_setzero_ps();
        const Lanes Dx(X), Dy(Y), Dz(Z);
        const int32_t Seed = ReadSeed(Ctx);
        float Out[4];
        for (int i = 0; i < 4; ++i) Out[i] = HeightOf(B, Point{Dx[i], Dy[i], Dz[i], 0.0f, 0.0f, 0.0f, Seed});
        __m128 R;
        Store(R, Out);
        return R;
    }

    // Surface layer of a biome: its colours, plus the upper part of the cave entrances. Every biome cuts the
    // same holes; the engine adds the layers up by weight.
    template<int I>
    static void BiomeEntry(const __m128* PX, const __m128* PY, const __m128* PZ,
                           const __m128* DX, const __m128* DY, const __m128* DZ, __m128* Out, const void* Ctx)
    {
        const BiomeRuntime& B = BiomeTable[I];
        if (!B.Planet) return;
        const PlanetRuntime& P = *B.Planet;
        const Points4 Pts(PX, PY, PZ, DX, DY, DZ, ReadSeed(Ctx));

        float Color[4];
        for (int i = 0; i < 4; ++i) Color[i] = static_cast<float>(PaletteOf(B, Pts.P[i]));
        Out[0] = _mm_setzero_ps(); // density unchanged
        Store(Out[1], Color);

        const float Voxel = VoxelSize(Ctx);
        const NearbyEntrances Nearby(P, Pts.Pos, Voxel);
        if (Nearby.Num == 0) return;

        float Change[4];
        for (int i = 0; i < 4; ++i)
        {
            Change[i] = 0.0f;
            const float Radius = std::sqrt(Dot(Pts.Pos[i], Pts.Pos[i]));
            const float Shaft  = std::clamp(Nearby.Distance(Pts.Pos[i], Voxel) / Voxel, -1.0f, 1.0f);
            if (Shaft >= 1.0f) continue;

            // What the engine has now (density before the layer pass) and what we want: min(ground, shaft).
            const float Depth  = P.BaseRadius + GroundHeight(P, Pts.P[i]) - Radius;
            const float Ground = std::clamp(Depth / Voxel, -1.0f, 1.0f);
            if (Shaft >= Ground) continue;

            // engine: density += 2 * Out[0] * Fade, and Fade goes 1 -> 0 through the topsoil
            const float Fade = std::clamp(1.0f - Depth / (P.BaseRadius - P.TopsoilRadius), 0.005f, 1.0f);
            Change[i] = (Shaft - Ground) / (2.0f * Fade);
        }
        Store(Out[0], Change);
    }

    // Every underground layer of a planet: caves, plus the lower part of the entrances.
    template<int I>
    static void CaveEntry(const __m128* PX, const __m128* PY, const __m128* PZ,
                          const __m128* DX, const __m128* DY, const __m128* DZ, __m128* Out, const void* Ctx)
    {
        const PlanetRuntime& P = PlanetTable[I];
        if (!P.Def) return;
        const CaveSettings& C = P.Def->Caves;

        const int32_t  PlanetSeed = ReadSeed(Ctx);
        const uint32_t NoiseSeed  = static_cast<uint32_t>(PlanetSeed) * 0x9E3779B1u + 0xCA7Eu;
        const float    Voxel      = VoxelSize(Ctx);
        const float    InvVoxel   = 1.0f / Voxel;
        const float    RoofRadius = P.TopsoilRadius - C.RoofThickness;
        const Points4  Pts(PX, PY, PZ, DX, DY, DZ, PlanetSeed);
        const NearbyEntrances Nearby(P, Pts.Pos, Voxel);

        float Density[4], Color[4];
        for (int i = 0; i < 4; ++i)
        {
            const V3 Pos = Pts.Pos[i];
            const float Radius = std::sqrt(Dot(Pos, Pos));

            // 1. caves, as a signed distance in voxels
            float Rock = 1.0f;
            int   ColorIndex = 0;
            if (Radius < RoofRadius + Voxel && Radius > C.SolidCoreRadius - Voxel)
            {
                float Wall;
                if (C.Shape)
                {
                    const CaveSample S = C.Shape(Pts.P[i]);
                    Wall = S.Distance;
                    ColorIndex = S.Color;
                }
                else // caverns: noise above a threshold; tunnels: where two noises are both near 0.5. 1.5 = typical noise slope
                {
                    const float Fc = 1.0f / C.CavernSize, Ft = 1.0f / C.TunnelSize;
                    const float Cavern = (C.CavernThreshold - Noise::Value(Pos.X * Fc, Pos.Y * Fc, Pos.Z * Fc, NoiseSeed)) * (C.CavernSize / 1.5f);
                    const float A = std::fabs(Noise::Value(Pos.X * Ft, Pos.Y * Ft, Pos.Z * Ft, NoiseSeed + 1u) - 0.5f);
                    const float B = std::fabs(Noise::Value(Pos.X * Ft, Pos.Y * Ft, Pos.Z * Ft, NoiseSeed + 2u) - 0.5f);
                    const float Tunnel = (std::max(A, B) - C.TunnelWidth) * (C.TunnelSize / 1.5f);
                    Wall = std::min(Cavern, Tunnel);
                    ColorIndex = Tunnel < Cavern ? 1 : 0;
                }
                Wall = std::max(Wall, Radius - RoofRadius);        // solid roof
                Wall = std::max(Wall, C.SolidCoreRadius - Radius); // solid centre
                Rock = std::clamp(Wall * InvVoxel, -1.0f, 1.0f);
            }

            // 2. entrances. Near the surface the engine fades cave layers in with weight = depth / topsoil
            //    thickness; divide by it so the tunnel is cut fully there too.
            const float Shaft = std::clamp(Nearby.Distance(Pos, Voxel) * InvVoxel, -1.0f, 1.0f);
            if (Shaft < Rock) Rock = Shaft;

            float Fade = 1.0f;
            if (Rock < 1.0f && Radius > P.TopsoilRadius - P.Def->HighestGround) // deeper down the weight is 1
            {
                const float Ground = P.BaseRadius + GroundHeight(P, Pts.P[i]);
                Fade = std::clamp((Ground - Radius) / (P.BaseRadius - P.TopsoilRadius), 0.05f, 1.0f);
            }

            Density[i] = 1.0f - (1.0f - Rock) / Fade;
            Color[i]   = static_cast<float>(CavePaletteOf(P, ColorIndex));
        }
        Store(Out[0], Density);
        Store(Out[1], Color);
    }

    // Chance per candidate spot of one placement.
    template<int I>
    static void PlacementDensity(const __m128* PX, const __m128* PY, const __m128* PZ,
                                 const __m128* DX, const __m128* DY, const __m128* DZ, __m128* Out, const void* Ctx)
    {
        const PlacementRuntime& R = PlacementTable[I];
        if (!R.Def) return;
        const Placement& D = *R.Def;
        if (!D.Custom && D.PatchSize <= 0.0f)
        {
            Out[0] = _mm_set1_ps(D.Density);
            return;
        }
        const int32_t PlanetSeed = ReadSeed(Ctx);
        const Points4 Pts(PX, PY, PZ, DX, DY, DZ, PlanetSeed);
        float Result[4];
        if (D.Custom)
        {
            for (int i = 0; i < 4; ++i) Result[i] = D.Custom(Pts.P[i]);
        }
        else
        {
            const uint32_t Seed = static_cast<uint32_t>(PlanetSeed) * 0x9E3779B1u + R.Salt;
            const float    F    = 1.0f / D.PatchSize;
            for (int i = 0; i < 4; ++i)
            {
                const V3 Pos = Pts.Pos[i];
                Result[i] = Noise::Value(Pos.X * F, Pos.Y * F, Pos.Z * F, Seed) >= D.Threshold ? D.Density : 0.0f;
            }
        }
        Store(Out[0], Result);
    }

    static void Nothing(const __m128*, const __m128*, const __m128*, const __m128*, const __m128*, const __m128*, __m128*, const void*)
    {
        // Out is zeroed by the caller: no density change, material decided by the other layers
    }

    // ---- tables of instances ----------------------------------------------------------------------------------
    template<int... I>
    static constexpr auto MakeTables(std::integer_sequence<int, I...>)
    {
        struct Tables
        {
            std::array<DirectionFn, sizeof...(I)> Weight{&BiomeWeight<I>...};
            std::array<DirectionFn, sizeof...(I)> Height{&BiomeHeight<I>...};
            std::array<EntryFn, sizeof...(I)>     Entry{&BiomeEntry<I>...};
        };
        return Tables{};
    }
    template<int... I>
    static constexpr std::array<EntryFn, sizeof...(I)> MakeCaves(std::integer_sequence<int, I...>) { return {&CaveEntry<I>...}; }
    template<int... I>
    static constexpr std::array<EntryFn, sizeof...(I)> MakePlacements(std::integer_sequence<int, I...>) { return {&PlacementDensity<I>...}; }

    static const auto BiomeFns     = MakeTables(std::make_integer_sequence<int, MaxBiomes>{});
    static const auto CaveFns      = MakeCaves(std::make_integer_sequence<int, MaxPlanets>{});
    static const auto PlacementFns = MakePlacements(std::make_integer_sequence<int, MaxPlacements>{});

    DirectionFn BiomeWeightFn(int Slot)  { return BiomeFns.Weight[Slot]; }
    DirectionFn BiomeHeightFn(int Slot)  { return BiomeFns.Height[Slot]; }
    EntryFn     BiomeEntryFn(int Slot)   { return BiomeFns.Entry[Slot]; }
    EntryFn     CaveEntryFn(int Slot)    { return CaveFns[Slot]; }
    EntryFn     PlacementFn(int Slot)    { return PlacementFns[Slot]; }
    EntryFn     NothingFn()              { return &Nothing; }
}
