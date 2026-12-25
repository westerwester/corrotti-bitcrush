@echo off
rem Copia CORROTTI BITCRUSH.vst3 nella cartella VST3 di sistema (richiede amministratore).
setlocal
cd /d "%~dp0"
set "SRC=build\CorrottiBitcrush_artefacts\Release\VST3\CORROTTI BITCRUSH.vst3"
set "DST=%CommonProgramFiles%\VST3\CORROTTI BITCRUSH.vst3"

if not exist "%SRC%" (
    echo [ERRORE] Plug-in non trovato: esegui prima build_windows.bat
    pause
    exit /b 1
)

net session >nul 2>nul
if errorlevel 1 (
    echo [ERRORE] Servono i permessi di amministratore: tasto destro ^> Esegui come amministratore.
    pause
    exit /b 1
)

if exist "%DST%" rmdir /s /q "%DST%"
xcopy "%SRC%" "%DST%" /E /I /Y >nul
if errorlevel 1 (
    echo [ERRORE] Copia non riuscita.
    pause
    exit /b 1
)
echo Installato in: %DST%
echo In FL Studio: Options ^> Manage plugins ^> Find installed plugins.
pause
