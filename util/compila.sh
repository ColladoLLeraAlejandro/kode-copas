#!/bin/bash
# Compila la app y deja el .bin en ~/juegos/kode-copas/copas.bin
cd "$(dirname "$0")/../app" || exit 1
. ~/.espressif/tools/activate_idf_v6.1.1.sh > /dev/null
# La copia local de componentes del instalador está incompleta: que los baje del registro de Espressif.
unset IDF_COMPONENT_LOCAL_STORAGE_URL
idf.py build || exit 1
cp build/copas.bin ../copas.bin && ls -la ../copas.bin
