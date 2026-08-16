@echo off
rem wsapi_record build
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
cl /nologo /std:c++17 /utf-8 /EHsc /O2 /Fe:build\wsapi_record.exe voice\wsapi_record.cpp ole32.lib avrt.lib
if errorlevel 1 exit /b 1
