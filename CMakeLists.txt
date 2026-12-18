# Astro-YLib
#
#   AstroYLibSDK  (INTERFACE) the headers a planet mod needs: include/YLib. No UE4SS needed.
#   AstroYLib     (SHARED)    the core, a UE4SS C++ mod. Installed as ue4ss/Mods/AstroYLib/dlls/main.dll.
#
# Build the core:  build.bat   (or: cmake -S . -B build && cmake --build build --config Game__Shipping__Win64)
# The core needs RE-UE4SS: the RE-UE4SS submodule, or -DRE_UE4SS_DIR=<path>.
# Pass -DYLIB_BUILD_CORE=OFF to only get the SDK target (planet mods that add this folder do not need it).
#
# After a build, build/Mods/AstroYLib/ is a ready-to-copy mod folder.
cmake_minimum_required(VERSION 3.22)
project(AstroYLib CXX)

option(YLIB_BUILD_CORE "Build the Astro-YLib core (needs RE-UE4SS)" ON)

add_library(AstroYLibSDK INTERFACE)
target_include_directories(AstroYLibSDK INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(AstroYLibSDK INTERFACE cxx_std_20)

if (NOT YLIB_BUILD_CORE)
    return()
endif()

if (NOT TARGET UE4SS)
    set(RE_UE4SS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/RE-UE4SS" CACHE PATH "Path to a RE-UE4SS checkout")
    if (NOT EXISTS "${RE_UE4SS_DIR}/CMakeLists.txt")
        message(FATAL_ERROR "RE-UE4SS not found at '${RE_UE4SS_DIR}'. Run: git submodule update --init --recursive (or pass -DRE_UE4SS_DIR=<path>).")
    endif()
    add_subdirectory("${RE_UE4SS_DIR}" RE-UE4SS)
endif()

add_library(AstroYLib SHARED
    src/Api.cpp
    src/Builder.cpp
    src/Catalog.cpp
    src/CoreMod.cpp
    src/Engine.cpp
    src/Generators.cpp
    src/Hook.cpp
    src/Native.cpp
    src/RegionNames.cpp
    src/Registry.cpp
    src/Sky.cpp
    src/Spawner.cpp
    src/Stock.cpp
)
target_include_directories(AstroYLib PRIVATE src)
target_link_libraries(AstroYLib PRIVATE AstroYLibSDK UE4SS)

# Ready-to-install folder: build/Mods/AstroYLib/{dlls/main.dll, enabled.txt}
set(YLIB_MOD_DIR "${CMAKE_BINARY_DIR}/Mods/AstroYLib")
add_custom_command(TARGET AstroYLib POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${YLIB_MOD_DIR}/dlls"
    COMMAND ${CMAKE_COMMAND} -E copy "$<TARGET_FILE:AstroYLib>" "${YLIB_MOD_DIR}/dlls/main.dll"
    COMMAND ${CMAKE_COMMAND} -E touch "${YLIB_MOD_DIR}/enabled.txt"
    COMMENT "Mod folder: ${YLIB_MOD_DIR}")
