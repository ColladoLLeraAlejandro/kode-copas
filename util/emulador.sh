#!/bin/bash
# Arranca la app sola en el emulador, en http://127.0.0.1:8765. "nuevo" la pone de fábrica.
cd "$(dirname "$0")/.." || exit 1; I=sim/salida/copas.img
[ -f sim/emu.pid ] && kill "$(cat sim/emu.pid)" 2>/dev/null && sleep 2
if [ "$1" = nuevo ] || [ ! -f $I ]; then herramientas/venv/bin/python util/imagen.py "$PWD/$I" | tail -1; fi
nohup ./herramientas/kode-emu/target/release/kode-emu run --firmware $I --save-state --no-open --no-wifi --sd sim/salida/tarjeta.img --port 8765 < /dev/null > sim/emu-app.log 2>&1 &
echo $! > sim/emu.pid
