/* SPDX-License-Identifier: GPL-3.0-or-later */
/* La cuenta: qué se ha bebido, cuándo y cuál es el tope. C puro, sin pantalla ni aparato. */
#ifndef COPAS_H_
#define COPAS_H_
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { CERVEZA, CUBATA, VINO, AGUA, TIPOS };

#define COPAS_TOPE_MIN 1
#define COPAS_TOPE_MAX 12
#define COPAS_TOPE_INI 4
#define COPAS_LOG      36   /* apuntes que se pueden deshacer; los más viejos se suman a la base */
#define COPAS_TXT_MAX  192  /* lo que cabe en un ajuste del Kode, con el cero final */
#define SIN_HORA       (-1)

typedef struct {
    uint8_t  tope;
    bool     empezada;          /* ya eligió el tope */
    uint16_t base[TIPOS];
    uint8_t  n;
    uint8_t  tipo[COPAS_LOG];
    int64_t  hora[COPAS_LOG];   /* segundos; SIN_HORA si no se sabe */
} copas_t;

void    copas_vacia(copas_t *c, uint8_t tope);
void    copas_suma(copas_t *c, int tipo, int64_t ahora);
int     copas_deshace(copas_t *c);                 /* el tipo quitado, o -1 */
int     copas_cuenta(const copas_t *c, int tipo);
int     copas_total(const copas_t *c);             /* sin contar aguas */
int     copas_desde_agua(const copas_t *c);        /* copas desde la última agua */
bool    copas_ultima(const copas_t *c, int *tipo, int64_t *hora);  /* última copa (no agua) */
int64_t copas_hora_de(const copas_t *c, int tipo);
/* reloj_real: si las horas son de reloj; si no, al volver a leerlas ya no valen. */
void    copas_escribe(const copas_t *c, bool reloj_real, char txt[COPAS_TXT_MAX]);
bool    copas_lee(copas_t *c, const char *txt);
#endif
