#!/bin/sh
# Compila la app para el Mac y deja las capturas en sim/salida
cd "$(dirname "$0")" || exit 1; mkdir -p salida; rm -f salida/*
[ -d /Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk ] && export SDKROOT=/Library/Developer/CommandLineTools/SDKs/MacOSX26.5.sdk
M=../app/main
cc -O2 -Wall -Wextra $SAN sim.c $M/escena.c $M/copas.c $M/lienzo.c $M/letras.c -lm -o copas_sim && ./copas_sim salida || exit 1
for f in salida/*.ppm; do ffmpeg -v error -y -i "$f" "${f%.ppm}.png" && rm "$f"; done
ffmpeg -v error -y -pattern_type glob -i 'salida/[0-9]*.png' -vf "tile=5x4:padding=8" -frames:v 1 salida/todo.png
