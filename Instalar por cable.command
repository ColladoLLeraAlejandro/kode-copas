#!/bin/bash
# Instala Copas en un Kode Dot conectado por USB. Solo escribe en el buzón de apps de KodeOS.
cd "$(dirname "$0")" || exit 1
P=(/dev/cu.usbmodem*)
[ -e "${P[0]}" ] || { echo "No veo el Kode. Enciéndelo, usa un cable USB-C de datos (no solo de carga) y vuelve a abrir esto."; exit 1; }
[ ${#P[@]} -gt 1 ] && { echo "Hay varios aparatos USB conectados: ${P[*]}. Deja solo el Kode y vuelve a abrir esto."; exit 1; }
read -r -p "Voy a instalar Copas en el Kode de ${P[0]}. ¿Sigo? (s/n) " r; [ "$r" = s ] || { echo "No he hecho nada."; exit 0; }
. ~/.espressif/tools/activate_idf_v6.1.1.sh > /dev/null; unset IDF_COMPONENT_LOCAL_STORAGE_URL
cd app && idf.py -p "${P[0]}" flash && echo && echo "Listo. El Kode se reinicia, la instala en unos diez segundos y la abre."
