@echo off
rem ============================================================================
rem  CORROTTI BITCRUSH - build per Windows 64-bit (Visual Studio 2022 + CMake)
rem  Uso:  build_windows.bat                (scarica JUCE 8.0.4 con git)
rem        build_windows.bat -DCORROTTI_JUCE_PATH=C:/percorso/JUCE
rem ============================================================================
setlocal
cd /d "%~dp0"

where cmake >nul 2>nul
if errorlevel 1 (
    echo [ERRORE] CMake non trovato. Installa CMake 3.22+ e aggiungilo al PATH.
    goto :fail
)

echo.
echo === [1/4] Configurazione (Visual Studio 2022, x64) ===
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 %*
if errorlevel 1 goto :fail

echo.
echo === [2/4] Compilazione VST3 + Standalone (Release) ===
cmake --build build --config Release --target CorrottiBitcrush_VST3 CorrottiBitcrush_Standalone --parallel
if errorlevel 1 goto :fail

echo.
echo === [3/4] Compilazione test DSP ===
cmake --build build --config Release --target corrotti_dsp_tests --parallel
if errorlevel 1 goto :fail

echo.
echo === [4/4] Esecuzione test DSP ===
build\Release\corrotti_dsp_tests.exe
if errorlevel 1 (
    echo [ATTENZIONE] Alcuni test DSP non sono passati: controlla l'output qui sopra.
)

echo.
echo ============================================================================
echo  FATTO. Plug-in:
echo    build\CorrottiBitcrush_artefacts\Release\VST3\CORROTTI BITCRUSH.vst3
echo  Per installarlo esegui install_vst3.bat come amministratore.
echo ============================================================================
pause
exit /b 0

:fail
echo.
echo [ERRORE] Build non riuscita. Leggi i messaggi qui sopra.
pause
exit /b 1
