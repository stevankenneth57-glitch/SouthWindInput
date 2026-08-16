@echo off
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
echo === settings.exe ===
dumpbin /headers build\settings.exe | findstr /i "entry subsystem"
echo === msgbox_test.exe ===
dumpbin /headers build\msgbox_test.exe | findstr /i "entry subsystem"
