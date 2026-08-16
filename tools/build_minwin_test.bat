@echo off
rem minwin_test build (对照实验)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
cl /nologo /std:c++17 /utf-8 /EHsc /Fe:build\minwin_test.exe voice\minwin_test.cpp user32.lib gdi32.lib /link /SUBSYSTEM:WINDOWS
if errorlevel 1 exit /b 1
echo minwin_test.exe built
