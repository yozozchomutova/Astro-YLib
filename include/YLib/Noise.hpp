/*
 * YLib/Noise.hpp - small, deterministic noise helpers for terrain functions.
 *
 * All of them are pure functions (safe on worker threads) and return the same value for the same
 * input on every machine, so a planet with the same seed always looks the same.
 */
#pragma once

#include "Types.hpp"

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
