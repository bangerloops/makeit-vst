@echo off
setlocal
set "PATH=%~dp0tools\cmake-3.30.5-windows-x86_64\bin;C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
call "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
if errorlevel 1 exit /b 1
cmake --build build --target MAKEIT_VST3 MAKEIT_Standalone MAKEIT_Tests
if errorlevel 1 exit /b 1
echo Build complete!
