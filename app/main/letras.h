/* SPDX-License-Identifier: OFL-1.1
 * Generado por herramientas/letras.py desde Outfit ExtraBold (SIL Open Font License). */
#ifndef LETRAS_H_
#define LETRAS_H_
#include <stdint.h>
typedef struct { uint16_t cod, avance; uint32_t ini; uint16_t largo; } letra_t;
#define LETRAS_N 111
extern const letra_t LETRAS[LETRAS_N];
extern const int16_t LETRAS_TRAZOS[];
#endif
