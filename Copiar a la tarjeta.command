#!/bin/bash
# Copia Copas (y su icono) a la microSD del Kode Dot. No borra ni formatea nada.
cd "$(dirname "$0")" || exit 1
echo; echo "Tarjetas y discos conectados:"; echo
IFS=$'\n'; D=()
for v in /Volumes/*; do [ -L "$v" ] || [ ! -w "$v" ] || D+=("$v"); done
[ ${#D[@]} = 0 ] && { echo "No veo ninguna tarjeta. Métela en el lector y vuelve a abrir esto."; exit 1; }
for i in "${!D[@]}"; do echo "  $((i+1))) ${D[$i]#/Volumes/}"; done
echo; read -r -p "Número de la tarjeta del Kode (o Intro para salir): " n
[[ "$n" =~ ^[0-9]+$ ]] && [ "$n" -ge 1 ] && [ "$n" -le ${#D[@]} ] || { echo "No he copiado nada."; exit 0; }
T="${D[$((n-1))]}"; mkdir -p "$T/.kode/appsdata/copas" && cp -X copas.bin "$T/copas.bin" && cp -X tarjeta/icono/app.json tarjeta/icono/icon.k64 "$T/.kode/appsdata/copas/" && rm -f "$T/._copas.bin" "$T/._.kode" "$T/.kode/._appsdata" "$T/.kode/appsdata/._copas" "$T/.kode/appsdata/copas/"._* && sync \
  && echo "Listo. Expulsa la tarjeta, métela en el Kode y busca Copas en tus apps." || echo "No se ha podido copiar."
