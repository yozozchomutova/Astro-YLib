/*
 * YLib/Noise.hpp - small, deterministic noise helpers for terrain functions.
 *
 * All of them are pure functions (safe on worker threads) and return the same value for the same
 * input on every machine, so a planet with the same seed always looks the same.
 */
#pragma once

#include "Types.hpp"

#include <cmath>
#include <cstdint>

namespace YLib::Noise
{
    // 0 below Edge0, 1 above Edge1, a smooth S-curve in between.
    float Smoothstep(float Edge0, float Edge1, float X);

    float Lerp(float A, float B, float T);

    // Mixes the planet seed with a "salt" number. Use a different salt for every independent pattern,
    // otherwise two patterns with the same frequency come out identical.
    uint32_t Seed(int32_t PlanetSeed, uint32_t Salt);

    // 3D value noise, 0..1 (most values near 0.5). Lattice spacing 1: features are about 1 unit wide.
    float Value(float X, float Y, float Z, uint32_t Seed);

    // Noise over DIRECTIONS (works in Weight / Height functions too).
    // Frequency = lattice cells per unit of direction. The planet is a unit sphere here, so a
    // frequency of 3 gives blobs about a third of the planet radius wide, 20 gives small bumps.
    float Sphere(const Point& P, float Frequency, uint32_t Salt);

    // Noise over POSITIONS (caves, placements; P.PX/PY/PZ must be set).
    // FeatureSize = lattice spacing in cm (4000 = features of about 40 m).
    float Space(const Point& P, float FeatureSize, uint32_t Salt);

    // 1 where N is 0.5, falling to 0 at N = 0 or 1. Turns round noise blobs into long thin ridges.
    float Ridge(float N);
}

// ---- implementation (header-only: planet mods and the core use the same code) ----

namespace YLib::Noise
{
    inline float Smoothstep(float Edge0, float Edge1, float X)
    {
        float T = (X - Edge0) / (Edge1 - Edge0);
        if (T < 0.0f) T = 0.0f;
        if (T > 1.0f) T = 1.0f;
        return T * T * (3.0f - 2.0f * T);
    }

    inline float Lerp(float A, float B, float T) { return A + (B - A) * T; }

    inline uint32_t Seed(int32_t PlanetSeed, uint32_t Salt)
    {
        return static_cast<uint32_t>(PlanetSeed) * 0x9E3779B1u + Salt * 0x85EBCA77u;
    }

    // Integer hash of a lattice corner -> 0..1.
    inline float LatticeValue(int32_t X, int32_t Y, int32_t Z, uint32_t Seed)
    {
        uint32_t H = Seed;
        H ^= static_cast<uint32_t>(X) * 0x8DA6B343u;
        H ^= static_cast<uint32_t>(Y) * 0xD8163841u;
        H ^= static_cast<uint32_t>(Z) * 0xCB1AB31Fu;
        H ^= H >> 15; H *= 0x2C1B3C6Du;
        H ^= H >> 12; H *= 0x297A2D39u;
        H ^= H >> 15;
        return static_cast<float>(H & 0xFFFFFF) / static_cast<float>(0xFFFFFF);
    }

    // Random values on an integer grid, smoothly blended in between.
    inline float Value(float X, float Y, float Z, uint32_t Seed)
    {
        const float Fx = std::floor(X), Fy = std::floor(Y), Fz = std::floor(Z);
        const int32_t Ix = static_cast<int32_t>(Fx), Iy = static_cast<int32_t>(Fy), Iz = static_cast<int32_t>(Fz);
        const float Tx = Smoothstep(0.0f, 1.0f, X - Fx);
        const float Ty = Smoothstep(0.0f, 1.0f, Y - Fy);
        const float Tz = Smoothstep(0.0f, 1.0f, Z - Fz);

        const float X00 = Lerp(LatticeValue(Ix, Iy,     Iz,     Seed), LatticeValue(Ix + 1, Iy,     Iz,     Seed), Tx);
        const float X10 = Lerp(LatticeValue(Ix, Iy + 1, Iz,     Seed), LatticeValue(Ix + 1, Iy + 1, Iz,     Seed), Tx);
        const float X01 = Lerp(LatticeValue(Ix, Iy,     Iz + 1, Seed), LatticeValue(Ix + 1, Iy,     Iz + 1, Seed), Tx);
        const float X11 = Lerp(LatticeValue(Ix, Iy + 1, Iz + 1, Seed), LatticeValue(Ix + 1, Iy + 1, Iz + 1, Seed), Tx);
        return Lerp(Lerp(X00, X10, Ty), Lerp(X01, X11, Ty), Tz);
    }

    inline float Sphere(const Point& P, float Frequency, uint32_t Salt)
    {
        return Value(P.X * Frequency, P.Y * Frequency, P.Z * Frequency, Seed(P.Seed, Salt));
    }

    inline float Space(const Point& P, float FeatureSize, uint32_t Salt)
    {
        const float F = 1.0f / FeatureSize;
        return Value(P.PX * F, P.PY * F, P.PZ * F, Seed(P.Seed, Salt));
    }

    inline float Ridge(float N) { return 1.0f - std::fabs(2.0f * N - 1.0f); }
}
