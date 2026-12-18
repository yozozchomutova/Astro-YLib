/*
 * YLib/Types.hpp - small value types used everywhere in the library.
 *
 * Units are Unreal units: 100 = 1 metre.
 */
#pragma once

#include <cmath>
#include <cstdint>
#include <string>

namespace YLib
{
    // Linear RGBA colour, 0..1 per channel (Unreal's FLinearColor).
    struct LinearColor
    {
        float R = 0.0f, G = 0.0f, B = 0.0f, A = 1.0f;
    };

    // A colour with a name. Names only have to be unique inside one biome (or the caves):
    // the library makes the palette key "<biome name>/<colour name>".
    struct NamedColor
    {
        std::wstring Name;
        LinearColor  Value;
    };

    struct Vector
    {
        double X = 0.0, Y = 0.0, Z = 0.0;
    };

    // The spot a terrain function is asked about.
    //
    // Terrain functions run on many worker threads at once. Only read your inputs and constants
    // in them: no global state that changes, no engine calls, no allocations if you can avoid it.
    struct Point
    {
        // Unit direction from the planet centre. Always set.
        float X = 0.0f, Y = 0.0f, Z = 0.0f;

        // Position relative to the planet centre, in cm. Set for colours, caves and placements.
        // It is 0 in Weight and Height functions (the engine only gives them a direction).
        float PX = 0.0f, PY = 0.0f, PZ = 0.0f;

        // The planet seed (Planet::Seed). Use it so the same planet always looks the same.
        int32_t Seed = 0;

        // Distance from the planet centre, in cm (0 in Weight / Height functions).
        float Radius() const { return std::sqrt(PX * PX + PY * PY + PZ * PZ); }
    };
}
