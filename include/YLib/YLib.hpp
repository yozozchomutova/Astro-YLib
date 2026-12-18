/*
 * YLib/YLib.hpp - everything a planet mod needs. Include this one header.
 *
 * Planet mods are plain DLLs loaded by the Astro-YLib core (see PlanetMod.hpp). They need no UE4SS
 * headers and no RE-UE4SS checkout: only this include folder and a C++20 compiler.
 */
#pragma once

#include "YLibApi.h"
#include "Types.hpp"
#include "Noise.hpp"
#include "Planet.hpp"
#include "Assets.hpp"
#include "Stock.hpp"
#include "PlanetMod.hpp"
