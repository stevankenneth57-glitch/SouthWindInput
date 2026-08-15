@echo off
rem SouthWindInput build wrapper (run from anywhere; loads vcvars64 then cmake+ninja)
setlocal
set "ROOT=%~dp0.."
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
  echo [ERROR] vcvars64.bat failed
  exit /b 1
)
cmake -S "%ROOT%" -B "%ROOT%\build" -G Ninja -DCMAKE_BUILD_TYPE=Debug
if errorlevel 1 (
  echo [ERROR] cmake configure failed
  exit /b 1
)
cmake --build "%ROOT%\build"
exit /b %errorlevel%
