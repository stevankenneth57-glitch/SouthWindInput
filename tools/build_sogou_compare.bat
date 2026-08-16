@echo off
rem sogou_compare build
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
cl /nologo /std:c++17 /utf-8 /EHsc /MDd /I core\include /Fe:build\sogou_compare.exe tools\sogou_compare.cpp build\core\southwind_core.lib
if errorlevel 1 exit /b 1
