/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "copas.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

void copas_vacia(copas_t *c, uint8_t tope)
{
    memset(c, 0, sizeof *c);
    c->tope = tope;
}

void copas_suma(copas_t *c, int tipo, int64_t ahora)
{
    if (tipo < 0 || tipo >= TIPOS) return;
    if (c->n == COPAS_LOG) {
        c->base[c->tipo[0]]++;
        memmove(&c->tipo[0], &c->tipo[1], (COPAS_LOG - 1) * sizeof c->tipo[0]);
        memmove(&c->hora[0], &c->hora[1], (COPAS_LOG - 1) * sizeof c->hora[0]);
        c->n--;
    }
    c->tipo[c->n] = (uint8_t)tipo;
    c->hora[c->n] = ahora;
    c->n++;
}

int copas_deshace(copas_t *c)
{
    return c->n ? c->tipo[--c->n] : -1;
}

int copas_cuenta(const copas_t *c, int tipo)
{
    int s = c->base[tipo];
    for (int i = 0; i < c->n; i++) s += c->tipo[i] == tipo;
    return s;
}

int copas_total(const copas_t *c)
{
    return copas_cuenta(c, CERVEZA) + copas_cuenta(c, CUBATA) + copas_cuenta(c, VINO);
}

int copas_desde_agua(const copas_t *c)
{
    int s = 0;
    for (int i = c->n - 1; i >= 0; i--) { if (c->tipo[i] == AGUA) return s; s++; }
    return s;
}

bool copas_ultima(const copas_t *c, int *tipo, int64_t *hora)
{
    for (int i = c->n - 1; i >= 0; i--)
        if (c->tipo[i] != AGUA) { *tipo = c->tipo[i]; *hora = c->hora[i]; return true; }
    return false;
}

int64_t copas_hora_de(const copas_t *c, int tipo)
{
    for (int i = c->n - 1; i >= 0; i--) if (c->tipo[i] == tipo) return c->hora[i];
    return SIN_HORA;
}

/* "1 tope empezada real origen b0 b1 b2 b3 APUNTES", y cada apunte son 4 letras: la bebida
 * y los minutos desde el origen en base 36 ("zzz" = no se sabe). Con 36 apuntes ocupa 183. */
static const char CIF[] = "0123456789abcdefghijklmnopqrstuvwxyz";
#define NO_MIN 46655

void copas_escribe(const copas_t *c, bool real, char txt[COPAS_TXT_MAX])
{
    int64_t o = SIN_HORA;
    for (int i = 0; i < c->n; i++) if (c->hora[i] >= 0 && (o < 0 || c->hora[i] < o)) o = c->hora[i];
    if (o < 0) o = 0;
    int k = snprintf(txt, COPAS_TXT_MAX, "1 %u %d %d %" PRId64 " %u %u %u %u ", c->tope, c->empezada, real, o,
                     c->base[0] % 1000U, c->base[1] % 1000U, c->base[2] % 1000U, c->base[3] % 1000U);
    for (int i = 0; i < c->n && k + 5 <= COPAS_TXT_MAX; i++) {
        int64_t m = c->hora[i] < 0 ? NO_MIN : (c->hora[i] - o) / 60;
        if (m > NO_MIN) m = NO_MIN;
        txt[k++] = "cbva"[c->tipo[i]];
        txt[k++] = CIF[m / 1296]; txt[k++] = CIF[m / 36 % 36]; txt[k++] = CIF[m % 36];
    }
    txt[k] = 0;
}

bool copas_lee(copas_t *c, const char *txt)
{
    unsigned ver, tope, b[4]; int emp, real, usado = 0; int64_t o;
    copas_t r;
    if (txt == NULL || sscanf(txt, "%u %u %d %d %" SCNd64 " %u %u %u %u %n", &ver, &tope, &emp, &real, &o,
                              &b[0], &b[1], &b[2], &b[3], &usado) < 9) return false;
    if (ver != 1 || tope < COPAS_TOPE_MIN || tope > COPAS_TOPE_MAX || usado == 0) return false;
    copas_vacia(&r, (uint8_t)tope);
    r.empezada = emp != 0;
    for (int i = 0; i < 4; i++) r.base[i] = (uint16_t)b[i];
    const char *p = txt + usado;
    while (*p && r.n < COPAS_LOG) {
        const char *q = strchr("cbva", p[0]); int m = 0;
        if (!q) return false;
        for (int i = 1; i <= 3; i++) {
            const char *d = p[i] ? strchr(CIF, p[i]) : NULL;
            if (!d) return false;
            m = m * 36 + (int)(d - CIF);
        }
        r.tipo[r.n] = (uint8_t)(p[0] == 'c' ? CERVEZA : p[0] == 'b' ? CUBATA : p[0] == 'v' ? VINO : AGUA);
        r.hora[r.n] = (!real || m == NO_MIN) ? SIN_HORA : o + (int64_t)m * 60;
        r.n++; p += 4;
    }
    *c = r;
    return true;
}
