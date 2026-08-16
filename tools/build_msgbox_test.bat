@echo off
rem msgbox_test build (WINDOWS subsystem wWinMain minimal)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
cl /nologo /std:c++17 /utf-8 /EHsc /Fe:build\msgbox_test.exe voice\msgbox_test.cpp user32.lib /link /SUBSYSTEM:WINDOWS
if errorlevel 1 exit /b 1
echo msgbox_test.exe built
