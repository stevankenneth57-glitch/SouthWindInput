@echo off
rem voice_cmd build (links sherpa-onnx C API + onnxruntime import libs)
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d C:\Users\Administrator\Documents\SouthWindInput
set "SHR=C:\Users\Administrator\Documents\sherpa-onnx-runtime\sherpa-onnx-v1.13.5-win-x64-shared-MT-Release"
cl /nologo /std:c++17 /utf-8 /EHsc /O2 /I "%SHR%\include" /Fe:build\voice_cmd.exe voice\voice_cmd.cpp "%SHR%\lib\sherpa-onnx-c-api.lib" "%SHR%\lib\onnxruntime.lib" ole32.lib avrt.lib
if errorlevel 1 exit /b 1
copy /y "%SHR%\bin\sherpa-onnx-c-api.dll" build\ >nul
copy /y "%SHR%\bin\onnxruntime.dll" build\ >nul
copy /y "%SHR%\bin\onnxruntime_providers_shared.dll" build\ >nul
echo voice_cmd.exe built (DLLs copied to build\)
