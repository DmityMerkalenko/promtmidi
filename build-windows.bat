@echo off
setlocal
cd /d "%~dp0"
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto failed
cmake --build build --config Release --target PromptMIDI_VST3 PromptMIDI_Standalone
if errorlevel 1 goto failed
echo Build complete: build\PromptMIDI_artefacts\Release\VST3
pause
exit /b 0
:failed
echo Build failed. See the messages above.
pause
exit /b 1
