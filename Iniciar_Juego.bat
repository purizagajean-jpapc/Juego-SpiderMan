@echo off
cd /d "%~dp0"
if exist "build\Release\Juego.exe" (
    start "" "build\Release\Juego.exe"
) else if exist "build\Juego.exe" (
    start "" "build\Juego.exe"
) else (
    echo No se encontro Juego.exe. Compila primero el proyecto.
    pause
)