@echo off
rem Builds AstroYLib.lib. On the first run it fetches the RE-UE4SS submodule
rem (pinned to the version the library is tested with). Its Unreal submodule is
rem private: your GitHub account must be linked to Epic Games.
setlocal
cd /d "%~dp0"

if not exist "RE-UE4SS\CMakeLists.txt" (
    git submodule update --init --recursive || goto :fail
)

cmake -S . -B build -G "Visual Studio 17 2022" || goto :fail
cmake --build build --config Game__Shipping__Win64 --target AstroYLib || goto :fail
echo.
echo Built: build\Game__Shipping__Win64\AstroYLib.lib
exit /b 0

:fail
echo.
echo Build failed.
exit /b 1
