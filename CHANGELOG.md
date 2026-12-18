# Changelog

## 0.2.0 (2026-12-18)
The library is now a **core** (a UE4SS mod) plus **planet mods** (plain DLLs the core loads).
* Planet mods use only `include/`: no UE4SS, RE-UE4SS, Rust or Epic-linked account needed to build one
* Versioned C interface (`YLibApi.h`): size-prefixed structs, append-only, interface version check
* Game addresses and asset paths live only in the core: after a game update, only the core needs a release
* Asset catalog: `Assets::` and `Resources::` are names, turned into game paths by the core
* `YLIB_PLANET_MOD(Setup)` replaces `YLib::Mod` / `YLIB_MOD`; `PlanetTemplate` is an enum
* The core loads `Mods/<Mod>/ylib/*.dll` (off with `disabled.txt` or `mods.txt`), checks biome names across mods
* `build.bat`; RE-UE4SS is a submodule pinned to `2352d15`

## 0.1.0 (2026-12-18)
First version, made from the CustomBiome prototype (v0.6.2).
* Planets: spawn, size, orbit, slots, solar-system and gateway registration
* Biomes from simple per-point functions (weight, height, colour), with weights normalised automatically
* Palette colours, region names
* Built-in or custom caves with surface entrances
* Placements: plants, rocks, resources (patches or custom density)
* Sky: atmosphere, clouds, auroras
* Experimental: placements on stock planets
* Several YLib mods can be loaded at once (chained hook, free-slot search)
