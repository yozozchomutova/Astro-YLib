/*
 * Noise.cpp - see YLib/Noise.hpp.
 */
#include <YLib/Noise.hpp>

#include <cmath>

namespace YLib::Noise
{
    float Smoothstep(float Edge0, float Edge1, float X)
    {
        float T = (X - Edge0) / (Edge1 - Edge0);
        if (T < 0.0f) T = 0.0f;
        if (T > 1.0f) T = 1.0f;
        return T * T * (3.0f - 2.0f * T);
    }

    float Lerp(float A, float B, float T) { return A + (B - A) * T; }

    uint32_t Seed(int32_t PlanetSeed, uint32_t Salt)
    {
        return static_cast<uint32_t>(PlanetSeed) * 0x9E3779B1u + Salt * 0x85EBCA77u;
    }

    // Integer hash of a lattice corner -> 0..1.
    static float LatticeValue(int32_t X, int32_t Y, int32_t Z, uint32_t Seed)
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
    float Value(float X, float Y, float Z, uint32_t Seed)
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

    float Sphere(const Point& P, float Frequency, uint32_t Salt)
    {
        return Value(P.X * Frequency, P.Y * Frequency, P.Z * Frequency, Seed(P.Seed, Salt));
    }

    float Space(const Point& P, float FeatureSize, uint32_t Salt)
    {
        const float F = 1.0f / FeatureSize;
        return Value(P.PX * F, P.PY * F, P.PZ * F, Seed(P.Seed, Salt));
    }

    float Ridge(float N) { return 1.0f - std::fabs(2.0f * N - 1.0f); }
}
