# Astro-YLib: static library for ASTRONEER UE4SS C++ mods.
#
# Use it from your mod's CMakeLists.txt:
#     add_subdirectory(path/to/Astro-YLib Astro-YLib)     # after add_subdirectory(RE-UE4SS)
#     target_link_libraries(MyMod PRIVATE AstroYLib)
#
# It needs the UE4SS target. If RE-UE4SS was not added yet, it is added from RE_UE4SS_DIR.
cmake_minimum_required(VERSION 3.22)

if (NOT TARGET UE4SS)
    project(AstroYLib CXX)
    set(RE_UE4SS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/RE-UE4SS" CACHE PATH "Path to a RE-UE4SS checkout")
    if (NOT EXISTS "${RE_UE4SS_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "RE-UE4SS not found at '${RE_UE4SS_DIR}'. Clone it there or pass -DRE_UE4SS_DIR=<path>.")
    endif()
    add_subdirectory("${RE_UE4SS_DIR}" RE-UE4SS)
endif()

add_library(AstroYLib STATIC
    src/Builder.cpp
    src/Engine.cpp
    src/Generators.cpp
    src/Hook.cpp
    src/Native.cpp
    src/Noise.cpp
    src/RegionNames.cpp
    src/Registry.cpp
    src/Sky.cpp
    src/Spawner.cpp
    src/Stock.cpp
)

target_include_directories(AstroYLib PUBLIC include PRIVATE src)
target_link_libraries(AstroYLib PUBLIC UE4SS)
