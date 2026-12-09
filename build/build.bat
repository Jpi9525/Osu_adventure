@echo off
REM Compila y ejecuta el juego en Windows con gcc (MinGW).
REM raylib ya viene incluido en build\raylib, no hay que instalar nada.
REM Uso, desde la carpeta del proyecto:  build\build.bat

cd /d "%~dp0.."

REM Cuando agreguemos mas archivos .c, se ponen aqui uno tras otro.
set FUENTES=src\main.c src\exploracion.c src\combate.c src\pantallas.c src\pila_estados.c src\rostro.c src\caballero.c src\luz.c src\nivel.c src\partitura.c src\partida.c src\cinematica.c src\cuenta.c src\texto.c src\libre.c src\ritmo.c

gcc %FUENTES% -o build\juego.exe -O2 -std=c99 -Wall -I build\raylib\include -L build\raylib\lib -lraylib -lopengl32 -lgdi32 -lwinmm

if %errorlevel% neq 0 (
    echo.
    echo *** Error al compilar. Revisa el mensaje de arriba. ***
    pause
    exit /b 1
)

build\juego.exe