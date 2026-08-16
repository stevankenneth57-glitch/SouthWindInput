@echo off
rem quick_query_check build wrapper
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
cl /nologo /std:c++17 /utf-8 /EHsc /MDd /I core\include /Fe:build\quick_check.exe tools\quick_query_check.cpp build\core\southwind_core.lib
if errorlevel 1 exit /b 1
