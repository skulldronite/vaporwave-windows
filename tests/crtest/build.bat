@echo off
rem builds the renderer test bench; usage: build.bat <output folder>
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
if not exist "%~1" mkdir "%~1"
cl /nologo /O2 /EHsc /std:c++17 /Fo"%~1\\" crtest.cpp winmm.lib shell32.lib /link /out:"%~1\crtest.exe"

