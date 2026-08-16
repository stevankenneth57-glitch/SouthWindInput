@echo off
rem settings.exe build (南风输入法设置窗口：语音热键配置)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
cl /nologo /std:c++17 /utf-8 /EHsc /O2 /Fe:build\settings.exe voice\settings_gui.cpp shell32.lib user32.lib gdi32.lib
if errorlevel 1 exit /b 1
copy /y build\settings.exe build\tsf\settings.exe >nul
echo settings.exe built (build\ and build\tsf\)
