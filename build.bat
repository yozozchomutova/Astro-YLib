@echo off
rem Builds the Astro-YLib core (a UE4SS C++ mod). It fetches / checks out the RE-UE4SS
rem submodule (pinned to the version the core is tested with). Its Unreal submodule is private:
rem your GitHub account must be linked to Epic Games.
rem
rem Result: build\Mods\AstroYLib\  -> copy it into <game>\Astro\Binaries\Win64\ue4ss\Mods\
setlocal
cd /d "%~dp0"

rem Always check out the pinned RE-UE4SS (fast when it is already there).
git submodule update --init --recursive || goto :fail

cmake -S . -B build -G "Visual Studio 17 2022" || goto :fail
cmake --build build --config Game__Shipping__Win64 --target AstroYLib || goto :fail
echo.
echo Built: build\Mods\AstroYLib\dlls\main.dll
echo Copy build\Mods\AstroYLib into ue4ss\Mods\
exit /b 0

:fail
echo.
echo Build failed.
exit /b 1
