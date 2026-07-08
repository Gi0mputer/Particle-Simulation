@echo off
rem Avvia la simulazione dalla root del repo (serve per trovare shaders/ e configs/)
cd /d "%~dp0"
if not exist "build\bin\Release\ParticleSimulation.exe" (
    echo Eseguibile non trovato: compila prima con build_and_run.ps1 o CMake
    pause
    exit /b 1
)
start "" "build\bin\Release\ParticleSimulation.exe" %*
