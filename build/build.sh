#!/bin/sh
# Compila y ejecuta el juego en macOS o Linux.
# Requiere raylib instalado (macOS: brew install raylib) y pkg-config.
# Uso, desde la carpeta del proyecto:  sh build/build.sh

cd "$(dirname "$0")/.." || exit 1

# Cuando agreguemos mas archivos .c, se ponen aqui uno tras otro.
FUENTES="src/main.c src/exploracion.c src/combate.c src/pantallas.c src/pila_estados.c src/rostro.c src/caballero.c src/luz.c src/nivel.c src/partitura.c src/partida.c src/cinematica.c src/cuenta.c src/texto.c src/libre.c src/ritmo.c"

gcc $FUENTES -o build/juego -O2 -std=c99 -Wall $(pkg-config --cflags --libs raylib) -lm \
    && ./build/juego
