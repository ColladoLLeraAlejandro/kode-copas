/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "escena.h"
#include "lienzo.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PI_F 3.14159265f
#define CREMA  0xF7E8CBU
#define TINTA  0x14161CU
#define ROSA   0xF2857FU
#define MOSTAZA 0xF4B02AU
#define BERMELL 0xE2432BU
#define LIMA   0xA9CC4AU
#define VINO_C 0xB3204FU
#define VINO_L 0xE8487AU
#define COLA   0x6B2E1AU
#define AZUL   0x7FCBDCU
#define AZUL_O 0x2B7F9EU

static const rgb_t C_BEBIDA[TIPOS] = { MOSTAZA, LIMA, VINO_L, AZUL };

typedef struct { rgb_t pared, motivo, sombra, mantel, mantel_o, borde, texto; } paleta_t;
enum { M_CALMA, M_MEDIO, M_CERCA, M_TOPE, M_PASADO, MOODS };
static const paleta_t PAL[MOODS] = {
    { 0x153F3EU, 0x24605AU, 0x0B2627U, 0xD63E2AU, 0xA92C22U, CREMA, CREMA },
    { 0x40284FU, 0x604074U, 0x271734U, 0xD63E2AU, 0xA92C22U, CREMA, CREMA },
    { 0x98480FU, 0xBC6420U, 0x652B08U, 0x1D5B57U, 0x123F3FU, CREMA, CREMA },
    { 0xD5371FU, 0xF0603CU, 0xA02416U, 0x22252FU, 0x14161CU, MOSTAZA, 0xFFF3DAU },
    { 0x0C0E14U, 0x1D212CU, 0x050609U, 0x4A1820U, 0x2F0F16U, 0x8C7A66U, CREMA },
};

enum { P_CUENTA, P_TOPE, P_BORRAR };

static copas_t  s_c;
static uint16_t *s_fondo;
static bool     s_fondo_ok;
static int      s_pant;
static uint8_t  s_tope_nuevo;
static salida_t s_sal;
static float    s_t;                 /* segundos desde que se abrió */
static paleta_t s_pal, s_pal_a; static int s_mood = -1; static float s_mood_t = 1;
static float    s_nivel[3];          /* lo lleno que está cada vaso */
static float    s_serv[3];           /* tiempo sirviéndose; <0 nada */
static float    s_serv_ini[3];
static float    s_quita[3];          /* tiempo desde que se quitó una; <0 nada */
static float    s_bomb[COPAS_TOPE_MAX];
static float    s_agua_t, s_plomos_t, s_tope_t, s_num_t[4], s_pulsa_t[2], s_pant_t, s_num_tope_t;
static char     s_msj[40]; static float s_msj_t, s_msj_dur;
static float    s_bloqueo, s_bloqueo_d; static int s_ultimo_toque; /* contra dobles toques al sumar y al deshacer */
static float    s_fresco;            /* segundos de cara despejada tras beber agua */

static float acota(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float tramo01(float t, float a, float b) { return acota((t - a) / (b - a), 0, 1); }
static float suave(float t) { return t * t * (3 - 2 * t); }
static float rebote(float t) { t = acota(t, 0, 1); return 1 + 2.7f * powf(t - 1, 3) + 1.7f * powf(t - 1, 2); }
static float campana(float t) { return t <= 0 || t >= 1 ? 0 : sinf(PI_F * t); }

static fila_t s_fila;
void app_fila(fila_t f) { s_fila = f; }

static int total(void) { return copas_total(&s_c); }

/* ---------------- Reglas de la app ---------------- */
static int mood_de(int tot, int tope)
{
    if (tot > tope) return M_PASADO;
    if (tot == tope) return M_TOPE;
    if (tot > 0 && tope - tot == 1) return M_CERCA;
    if (tot * 2 >= tope && tot > 0) return M_MEDIO;
    return M_CALMA;
}
static void mensaje(const char *m, float dur) { snprintf(s_msj, sizeof s_msj, "%s", m); s_msj_t = 0; s_msj_dur = dur; }
static void led(uint8_t r, uint8_t g, uint8_t b) { s_sal.led_cambia = true; s_sal.r = r; s_sal.g = g; s_sal.b = b; }
static float s_led_t = -1; static int s_led_modo;
static void led_ritmo(int modo) { s_led_modo = modo; s_led_t = 0; }

static void suma(int tipo, int64_t ahora)
{
    /* Un doble toque sin querer no cuenta dos; otra bebida distinta puede ir casi seguida. */
    if (s_bloqueo > (tipo == s_ultimo_toque ? 0.0f : 0.5f)) return;
    s_bloqueo = 0.9f; s_ultimo_toque = tipo;
    copas_suma(&s_c, tipo, ahora);
    s_sal.guardar = true;
    s_num_t[tipo] = 0;
    if (tipo == AGUA) {
        s_agua_t = 0; s_fresco = 20; s_sal.vibra = V_SUAVE; led_ritmo(AGUA); s_pulsa_t[1] = 0;
        mensaje("Agua. Bien visto.", 2.6f);
        return;
    }
    s_serv[tipo] = 0; s_serv_ini[tipo] = s_nivel[tipo]; s_quita[tipo] = -1;
    const int tot = total(), tope = s_c.tope, q = tope - tot;
    led_ritmo(tipo);
    if (q < 0) {
        static const char *const P[] = { "Saltaron los plomos", "Y van dos de más", "Esto ya es sobremesa", "Mañana hablamos" };
        s_plomos_t = 0; s_sal.vibra = V_PASADO; led_ritmo(11);
        mensaje(P[-q > 4 ? 3 : -q - 1], 5.5f);
    } else if (q == 0) {
        s_tope_t = 0; s_sal.vibra = V_TOPE; led_ritmo(10);
        mensaje("Tope. Hasta aquí.", 5.5f);
    } else if (q == 1) {
        s_sal.vibra = V_AVISO; mensaje("Queda una. Elígela bien.", 4.0f);
    } else {
        static const char *const S[3][3] = {
            { "Una cerveza, apuntada", "Otra cerveza", "Cerveza, y van varias" },
            { "Un cubata, apuntado", "Otro cubata", "Cubata, y van varios" },
            { "Un vino, apuntado", "Otro vino", "Vino, y van varios" } };
        int n = copas_cuenta(&s_c, tipo);
        s_sal.vibra = V_TOQUE;
        if (copas_desde_agua(&s_c) >= 2) mensaje("La siguiente, de agua", 3.2f);
        else mensaje(S[tipo][n > 3 ? 2 : (n > 1 ? 1 : 0)], 2.4f);
    }
}

static void deshace(void)
{
    if (s_bloqueo_d > 0) return;
    s_bloqueo_d = 0.35f; s_bloqueo = 0; s_pulsa_t[0] = 0;
    const int t = copas_deshace(&s_c);
    if (t < 0) { mensaje("Nada que deshacer", 1.8f); s_sal.vibra = V_SUAVE; return; }
    static const char *const Q[TIPOS] = { "Fuera una cerveza", "Fuera un cubata", "Fuera un vino", "Fuera un agua" };
    s_sal.guardar = true; s_sal.vibra = V_SUAVE; s_num_t[t] = 0; mensaje(Q[t], 2.2f);
    if (t < 3) { s_serv[t] = -1; s_quita[t] = 0; }
    s_plomos_t = -1; s_tope_t = -1; s_led_t = -1; led(0, 0, 0);
}

static void ve_a(int p) { s_pant = p; s_pant_t = 0; if (p == P_TOPE) s_tope_nuevo = s_c.tope; }
static void tope_cambia(int d)
{
    int n = s_tope_nuevo + d;
    if (n < COPAS_TOPE_MIN || n > COPAS_TOPE_MAX) { s_sal.vibra = V_SUAVE; return; }
    s_tope_nuevo = (uint8_t)n; s_num_tope_t = 0; s_sal.vibra = V_TOQUE;
}
static void tope_vale(void)
{
    s_c.tope = s_tope_nuevo; s_c.empezada = true; s_sal.guardar = true; s_sal.vibra = V_TOQUE;
    s_plomos_t = -1; ve_a(P_CUENTA); s_msj_t = 99; s_bloqueo = 0.6f; s_ultimo_toque = -1;
}
static void borra(void)
{
    copas_vacia(&s_c, s_c.tope); s_sal.guardar = true; s_sal.vibra = V_AVISO;
    for (int i = 0; i < 3; i++) { s_serv[i] = -1; s_quita[i] = -1; }
    s_plomos_t = -1; s_tope_t = -1; s_fresco = 0; s_msj_t = 99; led(0, 0, 0); s_led_t = -1;
    ve_a(P_TOPE);
}

void app_toque(int x, int y, int64_t ahora)
{
    if (s_pant_t < 0.25f) return;
    if (s_pant == P_CUENTA) {
        if (y < 132) { ve_a(P_TOPE); s_sal.vibra = V_SUAVE; }
        else if (y < 436) suma(x < 137 ? CERVEZA : (x < 273 ? CUBATA : VINO), ahora);
        else if (x < 205) deshace();
        else suma(AGUA, ahora);
    } else if (s_pant == P_TOPE) {
        if (y >= 160 && y < 335) { if (x < 160) tope_cambia(-1); else if (x > 250) tope_cambia(1); }
        else if (y >= 340 && y < 428) tope_vale();
        else if (y >= 428 && s_c.empezada) { ve_a(P_BORRAR); s_sal.vibra = V_AVISO; }
    } else {
        if (y >= 225 && y < 325) { ve_a(P_CUENTA); s_sal.vibra = V_SUAVE; }
        else if (y >= 335 && y < 440) borra();
    }
}

void app_boton(boton_t b, int64_t ahora)
{
    if (s_pant == P_CUENTA) {
        switch (b) {
        case B_IZQUIERDA: suma(CERVEZA, ahora); break;
        case B_ARRIBA:    suma(CUBATA, ahora); break;
        case B_DERECHA:   suma(VINO, ahora); break;
        case B_AZUL:      suma(AGUA, ahora); break;
        case B_ROJO:      deshace(); break;
        case B_ABAJO:     ve_a(P_TOPE); s_sal.vibra = V_SUAVE; break;
        }
    } else if (s_pant == P_TOPE) {
        switch (b) {
        case B_IZQUIERDA: tope_cambia(-1); break;
        case B_DERECHA: case B_ARRIBA: tope_cambia(1); break;
        case B_AZUL: tope_vale(); break;
        case B_ROJO: if (s_c.empezada) { ve_a(P_CUENTA); s_sal.vibra = V_SUAVE; } break;
        case B_ABAJO: if (s_c.empezada) { ve_a(P_BORRAR); s_sal.vibra = V_AVISO; } break;
        }
    } else {
        if (b == B_AZUL) borra();
        else if (b == B_ROJO) { ve_a(P_CUENTA); s_sal.vibra = V_SUAVE; }
    }
}

/* ---------------- Fondo ---------------- */
static const float ESTRELLAS[][3] = { /* x, y, tamaño */
    { 40, 176, 13 }, { 372, 168, 12 }, { 137, 208, 9 }, { 273, 214, 10 }, { 20, 262, 9 }, { 392, 262, 10 },
    { 137, 292, 13 }, { 274, 304, 12 }, { 66, 26, 0 }, { 344, 26, 0 }, { 70, 318, 7 }, { 341, 322, 7 }, { 205, 170, 8 } };

static void estrella(float x, float y, float r, rgb_t c, float a)
{
    lz_empieza();
    for (int i = 0; i < 16; i++) {
        float an = PI_F * (float)i / 8.0f, q = (i & 1) ? r * 0.2f : ((i & 2) ? r * 0.6f : r);
        float px = x + q * sinf(an), py = y - q * cosf(an);
        if (i) lz_l(px, py); else lz_a(px, py);
    }
    lz_rellena(c, a);
}

static void pinta_fondo(void)
{
    const paleta_t *p = &s_pal;
    lz_destino(s_fondo); lz_identidad(); lz_recorte(0, 0, LZ_W, LZ_H);
    lz_fondo(p->pared);
    lz_empieza(); lz_caja(0, 0, LZ_W, 350, 0); lz_grano_radial(p->motivo, 205, 215, 235, 0.34f, 0.0f);
    lz_empieza(); lz_caja(0, 0, LZ_W, 350, 0); lz_grano_radial(p->sombra, 205, 235, 300, -0.35f, 0.75f);
    for (unsigned i = 0; i < sizeof ESTRELLAS / sizeof ESTRELLAS[0]; i++)
        if (ESTRELLAS[i][2] > 0) estrella(ESTRELLAS[i][0], ESTRELLAS[i][1], ESTRELLAS[i][2] * 1.5f, p->motivo, 0.9f);
    /* mantel */
    lz_empieza(); lz_caja(-5, 344, LZ_W + 10, 170, 0); lz_rellena(p->mantel, 1);
    lz_empieza(); lz_caja(-5, 344, LZ_W + 10, 170, 0); lz_grano(p->mantel_o, 0, 372, 0.0f, 0, 520, 0.55f);
    lz_empieza();
    for (int i = -1; i < 18; i++) { float x = (float)i * 24.0f + 5; lz_a(x, 343); lz_l(x + 24, 343); lz_l(x + 12, 355); }
    lz_rellena(p->borde, 1);
    lz_empieza(); lz_a(-5, 343); lz_l(LZ_W + 5, 343); lz_trazo(5, p->borde, 1, false);
}

/* ---------------- Caras ---------------- */
typedef struct { float abre, mx, my, sonrisa, boca, mareo, rubor; rgb_t parpado; bool sobre_oscuro; } cara_t;

static void ojo(float x, float y, const cara_t *k, float fase)
{
    const float r = 10.5f;
    if (k->abre < 0.12f) {
        lz_empieza(); lz_a(x - 9, y); lz_q(x, y + 7, x + 9, y);
        lz_trazo(4.5f, k->sobre_oscuro ? CREMA : TINTA, 1, false); return;
    }
    lz_empieza(); lz_elipse(x, y, r, r * 1.08f); lz_rellena(CREMA, 1);
    if (k->mareo > 0.75f) {
        lz_empieza();
        for (int i = 0; i <= 26; i++) {
            float a = (float)i * 0.55f - s_t * 5.0f + fase, q = 1.0f + (float)i * 0.3f;
            if (i) lz_l(x + q * cosf(a), y + q * sinf(a)); else lz_a(x + q * cosf(a), y + q * sinf(a));
        }
        lz_trazo(2.4f, TINTA, 1, false);
    } else {
        lz_empieza(); lz_elipse(x + k->mx * 4, y + 1 + k->my * 4, 5.6f, 6.2f); lz_rellena(TINTA, 1);
        lz_empieza(); lz_elipse(x + k->mx * 4 + 2, y - 1.5f + k->my * 4, 1.9f, 1.9f); lz_rellena(CREMA, 1);
    }
    if (k->abre < 0.98f && k->mareo <= 0.75f) { /* párpado de sueño: el casquete de arriba del ojo */
        const float R = r + 1, b = -R + 2 * R * (1 - k->abre), a0 = asinf(acota(b / R, -1, 1));
        lz_empieza();
        for (int i = 0; i <= 12; i++) { float a = -PI_F - a0 + (PI_F + 2 * a0) * (float)i / 12; if (i) lz_l(x + R * cosf(a), y + R * sinf(a)); else lz_a(x + R * cosf(a), y + R * sinf(a)); }
        lz_rellena(k->parpado, 1);
        lz_empieza(); lz_a(x - R * cosf(a0), y + b); lz_l(x + R * cosf(a0), y + b); lz_trazo(3, TINTA, 1, false);
    }
}
static void cara(float x, float y, const cara_t *k, bool solo_ojos)
{
    if (!solo_ojos && k->rubor > 0.02f) {
        lz_empieza(); lz_elipse(x - 25, y + 13, 8.5f, 6.5f); lz_elipse(x + 25, y + 13, 8.5f, 6.5f);
        lz_rellena(0xEF5B5BU, 0.25f + 0.65f * k->rubor);
    }
    ojo(x - 14, y, k, 0); ojo(x + 14, y, k, 2);
    if (solo_ojos) return;
    if (k->boca > 0.08f) {
        lz_empieza(); lz_elipse(x, y + 20, 6 + 3 * k->boca, 9 * k->boca + 1); lz_rellena(TINTA, 1);
        lz_empieza(); lz_elipse(x, y + 20 + 5 * k->boca, 4 + 1.5f * k->boca, 4 * k->boca); lz_rellena(ROSA, 1);
    } else {
        float s = k->sonrisa, o = k->mareo > 0.6f ? 4.0f * sinf(s_t * 3) : 0;
        lz_empieza(); lz_a(x - 10, y + 18 - s * 2);
        if (k->mareo > 0.75f) { lz_q(x - 5, y + 11 + o, x, y + 18); lz_q(x + 5, y + 25 - o, x + 10, y + 18); }
        else lz_q(x, y + 18 + s * 11, x + 10, y + 18 - s * 2);
        lz_trazo(4.4f, k->sobre_oscuro ? CREMA : TINTA, 1, false);
    }
}

/* La cara sube cuando el vaso se vacía, para que no la tapen la espuma ni los hielos. */
static float cara_y(int i, float nivel)
{
    static const float LL[3] = { -62, -55, -104 }, VA[3] = { -84, -97, -104 };
    return VA[i] + (LL[i] - VA[i]) * suave(i == 1 ? tramo01(nivel, 0.68f, 0.9f) : tramo01(nivel, 0.15f, 0.6f));
}

/* ---------------- Vasos ---------------- */
/* Líquido entre el fondo (yb) y la superficie, siguiendo la pared del vaso. */
typedef float (*pared_f)(float h); /* media anchura a la altura h (0 fondo, 1 borde) */
static void liquido(pared_f w, float cx, float yb, float alto, float nivel, float ola, float fase, rgb_t c, rgb_t osc)
{
    if (nivel < 0.02f) return;
    lz_empieza();
    lz_a(cx - w(0), yb);
    for (int i = 1; i <= 9; i++) { float h = nivel * (float)i / 9.0f; if (i < 9) lz_l(cx - w(h), yb - h * alto); }
    for (int i = 0; i <= 8; i++) {
        float u = (float)i / 8.0f * 2 - 1;
        lz_l(cx + u * w(nivel), yb - nivel * alto + ola * sinf(u * 3.4f + fase));
    }
    for (int i = 8; i >= 0; i--) { float h = nivel * (float)i / 9.0f; lz_l(cx + w(h), yb - h * alto); }
    lz_rellena(c, 1);
    lz_grano(osc, cx - 10, yb - alto * 0.75f, 0.0f, cx + 26, yb + 14, 0.6f);
}
static void burbujas(float cx, float yb, float alto, float nivel, float an, int n, float vel, rgb_t c)
{
    if (nivel < 0.15f) return;
    lz_empieza();
    for (int i = 0; i < n; i++) {
        float f = fmodf(s_t * vel * (0.7f + 0.13f * (float)(i % 5)) + (float)i * 0.377f, 1.0f);
        float x = cx + an * sinf((float)i * 2.7f) + 2.5f * sinf(s_t * 3 + (float)i), r = 1.6f + 1.1f * (float)(i % 3);
        float y = yb - 5 - f * (nivel * alto - 10);
        lz_elipse(x, y, r, r);
    }
    lz_rellena(c, 0.75f);
}
static void salpica(float x, float y, float t, rgb_t c)
{
    if (t < 0.12f || t > 1.0f) return;
    lz_empieza();
    for (int i = 0; i < 9; i++) {
        float tt = t - 0.12f - 0.055f * (float)i; if (tt < 0 || tt > 0.5f) continue;
        float vx = ((i & 1) ? 1.0f : -1.0f) * (30.0f + 13.0f * (float)(i % 4)), vy = -150.0f - 18.0f * (float)(i % 3);
        float r = 4.2f * (1 - tt * 1.6f); if (r < 0.6f) continue;
        lz_elipse(x + vx * tt, y + vy * tt + 420 * tt * tt, r, r);
    }
    lz_rellena(c, 1);
}
static void chorro(float x, float ysup, float t, rgb_t c, rgb_t brillo)
{
    if (t < 0.08f || t > 0.86f) return;
    float cab = -192 + (ysup + 192) * tramo01(t, 0.08f, 0.2f), cola = -192 + (ysup + 192) * tramo01(t, 0.72f, 0.86f);
    if (cab - cola < 4) return;
    float v[12];
    for (int i = 0; i < 6; i++) { float u = (float)i / 5; v[2 * i] = x + 2.2f * sinf(u * 7 - s_t * 22) * u; v[2 * i + 1] = cola + (cab - cola) * u; }
    lz_empieza(); lz_curva(v, 6); lz_trazo(13, c, 1, false);
    for (int i = 0; i < 6; i++) v[2 * i] -= 2.5f;
    lz_empieza(); lz_curva(v, 6); lz_trazo(3.5f, brillo, 0.8f, false);
}

static float w_jarra(float h)  { return 35 + 3.5f * h; }
static float w_cubata(float h) { return 26 + 10.0f * h; }
static float w_vino(float h)
{
    h = acota(h, 0, 1);
    return h < 0.42f ? 40.0f * sqrtf(1 - (1 - h / 0.42f) * (1 - h / 0.42f)) + 1 : 41.0f - 14.0f * powf((h - 0.42f) / 0.58f, 1.7f);
}

typedef struct { float nivel, ola, fase, serv; cara_t cara; rgb_t linea; bool solo_ojos; } vaso_t;

static void jarra(const vaso_t *v)
{
    const float cx = -9;
    if (v->solo_ojos) { cara(cx, -72, &v->cara, true); return; }
    lz_empieza(); lz_a(cx + 40, -98); lz_c(cx + 78, -106, cx + 78, -26, cx + 38, -32); lz_trazo(12, v->linea, 1, false);
    lz_empieza(); lz_a(cx - 41, -124); lz_l(cx + 41, -124); lz_l(cx + 37, -6); lz_q(cx + 37, 0, cx + 30, 0);
    lz_l(cx - 30, 0); lz_q(cx - 37, 0, cx - 37, -6); lz_rellena(CREMA, 0.16f);
    liquido(w_jarra, cx, -7, 112, v->nivel * 0.88f, v->ola, v->fase, MOSTAZA, 0xD9791AU);
    burbujas(cx, -7, 112, v->nivel * 0.88f, 27, 9, 0.35f, 0xFFE9A8U);
    if (v->nivel > 0.04f) { /* espuma */
        float ys = -7 - v->nivel * 0.88f * 112, g = 8 + 13 * v->nivel, m = 1.6f * sinf(s_t * 2.1f);
        float p[] = { cx - 37, ys + 3, cx - 40, ys - g * 0.7f, cx - 27, ys - g * 1.25f - m, cx - 13, ys - g * 0.95f, cx, ys - g * 1.5f + m,
                      cx + 14, ys - g * 1.0f, cx + 28, ys - g * 1.3f - m, cx + 40, ys - g * 0.7f, cx + 37, ys + 3, cx + 22, ys + 8, cx + 4, ys + 3, cx - 18, ys + 9 };
        lz_empieza(); lz_mancha(p, 12); lz_rellena(0xFFF6E2U, 1); lz_grano(0xE9CF9CU, 0, ys - g * 1.4f, 0.0f, 0, ys + 12, 0.45f);
        if (v->nivel > 0.8f) { float q = 26 * tramo01(v->nivel, 0.8f, 1); lz_empieza(); lz_caja(cx - 41, ys - 8, 11, 12 + q, 5.5f); lz_rellena(0xFFF6E2U, 1); }
    }
    lz_empieza(); lz_a(cx - 41, -124); lz_l(cx - 37, -8); lz_q(cx - 36, 0, cx - 28, 0); lz_l(cx + 28, 0); lz_q(cx + 36, 0, cx + 37, -8); lz_l(cx + 41, -124);
    lz_trazo(6.5f, v->linea, 1, false);
    lz_empieza(); lz_a(cx - 27, -96); lz_l(cx - 26, -88); lz_a(cx - 26, -30); lz_l(cx - 25, -18); lz_trazo(5, CREMA, 0.75f, false);
    if (v->serv > 0.9f) cara(cx, cara_y(0, v->nivel), &v->cara, false);
}

static void cubata(const vaso_t *v)
{
    if (v->solo_ojos) { cara(0, -62, &v->cara, true); return; }
    /* pajita, por detrás */
    lz_empieza(); lz_a(6, -40); lz_l(25, -152); lz_l(44, -160); lz_trazo(9, 0xFFF6E2U, 1, false);
    lz_empieza(); for (int i = 0; i < 6; i++) { float u = (float)i / 6; float x = 6 + 19 * u + 1, y = -40 - 112 * u - 6; lz_a(x - 4, y + 2); lz_l(x + 4, y - 3); }
    lz_trazo(5, BERMELL, 1, false);
    lz_empieza(); lz_a(-38, -132); lz_l(38, -132); lz_l(28, -5); lz_q(27, 0, 21, 0); lz_l(-21, 0); lz_q(-27, 0, -28, -5); lz_rellena(CREMA, 0.16f);
    liquido(w_cubata, 0, -8, 118, v->nivel * 0.86f, v->ola, v->fase, 0x8A3F1FU, 0x4A1C10U);
    /* hielos: flotan con el nivel; con el vaso vacío descansan en el fondo */
    const float ys = -8 - v->nivel * 0.86f * 118;
    static const float HX[3] = { -15, 13, -2 }, HA[3] = { 0.3f, -0.45f, 0.9f }, HD[3] = { 6, 10, 34 };
    for (int i = 0; i < 3; i++) {
        float y = ys + HD[i] + 2 * sinf(s_t * 1.7f + (float)i * 2) - 9 * campana(tramo01(v->serv, 0.25f + 0.1f * (float)i, 0.85f)); if (y > -22) y = -22;
        float x = HX[i]; if (ys + HD[i] > -22) x = HX[i] * 0.8f;
        if (i == 2 && v->nivel < 0.75f) continue;
        lz_guarda(); lz_mueve(x, y); lz_gira(HA[i] + 0.12f * sinf(s_t * 1.1f + (float)i) + v->ola * 0.03f);
        lz_empieza(); lz_caja(-12, -12, 24, 24, 5); lz_rellena(0xDFF1EEU, 0.62f); lz_trazo(2.5f, 0xFFFFFFU, 0.85f, true);
        lz_empieza(); lz_a(-6, -5); lz_l(0, -6); lz_trazo(3, 0xFFFFFFU, 0.9f, false); lz_recupera();
    }
    burbujas(0, -8, 118, v->nivel * 0.86f, 19, 7, 0.45f, 0xF3C79AU);
    lz_empieza(); lz_a(-38, -132); lz_l(-28, -8); lz_q(-27, 0, -20, 0); lz_l(20, 0); lz_q(27, 0, 28, -8); lz_l(38, -132); lz_trazo(6.5f, v->linea, 1, false);
    /* rodaja de lima en el borde */
    lz_guarda(); lz_mueve(-34, -134); lz_gira(-0.25f + 0.05f * sinf(s_t * 1.3f) + v->ola * 0.03f);
    lz_empieza(); lz_elipse(0, 0, 19, 19); lz_rellena(0x6E9E2AU, 1); lz_empieza(); lz_elipse(0, 0, 15, 15); lz_rellena(0xE9F2B8U, 1);
    lz_empieza(); for (int i = 0; i < 6; i++) { float a = PI_F * (float)i / 3 + 0.12f, b = a + 0.8f; lz_a(3 * cosf((a + b) / 2), 3 * sinf((a + b) / 2)); lz_l(13 * cosf(a), 13 * sinf(a)); lz_l(13.8f * cosf((a + b) / 2), 13.8f * sinf((a + b) / 2)); lz_l(13 * cosf(b), 13 * sinf(b)); }
    lz_rellena(LIMA, 1); lz_recupera();
    lz_empieza(); lz_a(-24, -104); lz_l(-22, -86); lz_trazo(5, CREMA, 0.75f, false);
    if (v->serv > 0.9f) cara(0, cara_y(1, v->nivel), &v->cara, false);
}

static void vino(const vaso_t *v)
{
    if (v->solo_ojos) { cara(0, -104, &v->cara, true); return; }
    lz_empieza(); lz_a(-30, -1); lz_q(-4, -4, -4, -16); lz_l(-3.5f, -58); lz_l(3.5f, -58); lz_l(4, -16); lz_q(4, -4, 30, -1); lz_q(0, 5, -30, -1); lz_rellena(v->linea, 1);
    lz_trazo(4, v->linea, 1, true);
    lz_empieza(); lz_a(-w_vino(1), -156); for (int i = 9; i >= 0; i--) { float h = (float)i / 10; lz_l(-w_vino(h), -58 - h * 98); }
    for (int i = 0; i <= 10; i++) { float h = (float)i / 10; lz_l(w_vino(h), -58 - h * 98); }
    lz_rellena(CREMA, 0.16f);
    liquido(w_vino, 0, -60, 96, v->nivel * 0.68f, v->ola * 1.3f, v->fase, VINO_C, 0x6A0F36U);
    if (v->nivel > 0.05f) { float h = v->nivel * 0.68f, y = -60 - h * 96; lz_empieza(); lz_elipse(0, y, w_vino(h) - 2, 3.2f); lz_rellena(VINO_L, 1); }
    lz_empieza(); lz_a(-w_vino(1), -156); for (int i = 9; i >= 0; i--) { float h = (float)i / 10; lz_l(-w_vino(h), -58 - h * 98); }
    for (int i = 0; i <= 10; i++) { float h = (float)i / 10; lz_l(w_vino(h), -58 - h * 98); }
    lz_trazo(6, v->linea, 1, false);
    lz_empieza(); lz_a(-27, -128); lz_q(-31, -118, -31, -108); lz_trazo(5, CREMA, 0.75f, false);
    if (v->serv > 0.9f) cara(0, -104, &v->cara, false);
}

/* ---------------- Guirnalda ---------------- */
static void sitio(int i, int n, float *x, float *y)
{
    float u = n > 1 ? (float)i / (float)(n - 1) * 2 - 1 : 0;
    float an = n < 6 ? 90.0f + 20.0f * (float)n : 176.0f; if (an > 176) an = 176;
    *x = 205 + u * an;
    float q = (*x - 205) / 217; *y = 62 + 54 * (1 - q * q) + 1.5f * sinf(s_t * 0.9f + *x * 0.02f);
}
static void bombilla(float x, float y, float r, float on, rgb_t c, float balanceo, rgb_t apagada)
{
    lz_guarda(); lz_mueve(x, y); lz_gira(balanceo);
    if (on > 0.05f) { lz_empieza(); lz_elipse(0, r * 1.5f, r * 2.7f, r * 2.7f); lz_grano_radial(c, 0, r * 1.5f, r * 2.7f, 0.75f * on, -0.05f); }
    const float b[] = { 0, r * 0.35f, r * 0.72f, r * 0.85f, r, r * 1.6f, r * 0.6f, r * 2.35f, 0, r * 2.65f, -r * 0.6f, r * 2.35f, -r, r * 1.6f, -r * 0.72f, r * 0.85f };
    lz_empieza(); lz_mancha(b, 8); lz_rellena(lz_mezcla(apagada, c, on), 1);
    lz_trazo(2.6f, on > 0.5f ? 0xFFF6E2U : lz_mezcla(apagada, CREMA, 0.45f), 1, true);
    if (on > 0.4f) { lz_empieza(); lz_elipse(-r * 0.3f, r * 1.35f, r * 0.24f, r * 0.42f); lz_rellena(0xFFFFFFU, 0.9f * on); }
    lz_empieza(); lz_caja(-r * 0.5f, -r * 0.35f, r, r * 0.95f, 2); lz_rellena(TINTA, 1);
    lz_recupera();
}
static void guirnalda(int n, const float *on, const rgb_t *col, float tension)
{
    float v[26];
    for (int i = 0; i < 13; i++) { float x = -12 + 434.0f * (float)i / 12, q = (x - 205) / 217; v[2 * i] = x; v[2 * i + 1] = 62 + 54 * (1 - q * q) + 1.5f * sinf(s_t * 0.9f + x * 0.02f); }
    lz_empieza(); lz_curva(v, 13); lz_trazo(4.5f, TINTA, 1, false);
    const float r = n > 10 ? 9.5f : (n > 7 ? 11 : 13);
    for (int i = 0; i < n; i++) {
        float x, y; sitio(i, n, &x, &y);
        bombilla(x, y, r, on[i], col[i], 0.08f * sinf(s_t * 1.4f + (float)i * 1.3f) * (1 + tension * 3), lz_mezcla(s_pal.pared, s_pal.sombra, 0.45f));
    }
}

/* ---------------- Pantallas ---------------- */
static void boton(float x, float y, float w, float h, const char *t, float tam, rgb_t f, rgb_t c)
{
    lz_empieza(); lz_caja(x + 3, y + 5, w, h, h * 0.32f); lz_rellena(TINTA, 0.55f);
    lz_empieza(); lz_caja(x, y, w, h, h * 0.32f); lz_rellena(f, 1);
    lz_texto(t, x + w / 2, y + h / 2 + tam * 0.34f, tam, 0, c, 1, 0.5f);
}
static void gota(float x, float y, float r, rgb_t c)
{
    lz_empieza(); lz_a(x, y - r * 1.6f); lz_c(x + r * 0.5f, y - r * 0.7f, x + r, y - r * 0.3f, x + r, y + r * 0.2f);
    lz_c(x + r, y + r * 1.35f, x - r, y + r * 1.35f, x - r, y + r * 0.2f); lz_c(x - r, y - r * 0.3f, x - r * 0.5f, y - r * 0.7f, x, y - r * 1.6f);
    lz_rellena(c, 1);
    lz_empieza(); lz_a(x - r * 0.45f, y + r * 0.25f); lz_q(x - r * 0.4f, y + r * 0.65f, x, y + r * 0.7f); lz_trazo(r * 0.24f, 0xFFFFFFU, 0.9f, false);
}

static void colores(rgb_t col[COPAS_TOPE_MAX], float apagon)
{
    int k = 0;
    for (int t = 0; t < 3; t++) for (int j = 0; j < s_c.base[t] && k < COPAS_TOPE_MAX; j++) col[k++] = C_BEBIDA[t];
    for (int i = 0; i < s_c.n && k < COPAS_TOPE_MAX; i++) if (s_c.tipo[i] != AGUA) col[k++] = C_BEBIDA[s_c.tipo[i]];
    while (k < COPAS_TOPE_MAX) col[k++] = MOSTAZA;
    (void)apagon;
}

static void hace(int64_t ahora, char *b, size_t n)
{
    int tipo; int64_t h;
    static const char *const N[3] = { "cerveza", "cubata", "vino" };
    if (!copas_ultima(&s_c, &tipo, &h)) { snprintf(b, n, "%s", total() ? "" : "Toca lo que te sirvan"); return; }
    if (h < 0 || ahora < 0) { snprintf(b, n, "Lo último: %s", N[tipo]); return; }
    long m = (long)((ahora - h) / 60); if (m < 0) m = 0;
    if (m < 1) snprintf(b, n, "Última: ahora mismo");
    else if (m < 60) snprintf(b, n, "Última: hace %ld min", m);
    else if (m < 720) snprintf(b, n, "Última: hace %ld h %02ld", m / 60, m % 60);
    else snprintf(b, n, "Última: hace un buen rato");
}

static void personajes(bool solo_ojos)
{
    static const float X[3] = { 70, 205, 341 };
    const int tot = total(); const float r = (float)tot / (float)s_c.tope; const bool pas = tot > s_c.tope;
    for (int i = 0; i < 3; i++) {
        const float t = s_serv[i]; vaso_t v; memset(&v, 0, sizeof v);
        float mareo = pas && copas_cuenta(&s_c, i) ? 0.9f : 0, lado = s_t * (1.1f + 0.13f * (float)i) + (float)i * 2, parp = fmodf(s_t + (float)i * 1.37f, 3.9f);
        if (s_fresco > 0) mareo *= 0.5f;
        v.nivel = s_nivel[i]; v.serv = t < 0 ? 9 : t; v.linea = CREMA; v.solo_ojos = solo_ojos;
        v.ola = 1.5f + (t >= 0 ? 5 * (1 - tramo01(t, 0.6f, 1.6f)) : 0) + (pas ? 2.5f : 0); v.fase = s_t * (t >= 0 ? 11.0f : 2.6f) + (float)i;
        cara_t *k = &v.cara;
        k->abre = parp < 0.13f ? 0 : acota(1.12f - 0.5f * acota(r, 0, 1) * (s_fresco > 0 ? 0.2f : 1), 0, 1); k->mareo = mareo; k->rubor = acota(r * 0.95f - 0.15f, 0, 1);
        k->mx = 0.75f * sinf(s_t * 0.37f + (float)i * 0.5f); k->my = 0.2f; k->sonrisa = s_mood == M_TOPE ? 0.15f : 0.9f;
        float cara_h = i == 2 ? 0.35f : 0.42f; k->sobre_oscuro = s_nivel[i] < 0.55f || i > 0;
        k->parpado = i == 0 ? 0xE2951FU : (i == 1 ? 0x70331AU : 0x8E1A40U);
        if (k->abre > 0.05f && copas_cuenta(&s_c, i) == 0) { k->abre = parp < 0.13f ? 0 : 1; k->rubor = 0; if (!pas) k->mareo = 0; }
        if (s_nivel[i] < (i < 2 ? 0.62f : cara_h)) k->parpado = lz_mezcla(s_pal.pared, CREMA, 0.16f);
        float sx = 1, sy = 1, dy = 0, gir = (0.012f + 0.028f * acota(r, 0, 1) + (pas ? 0.055f : 0)) * sinf(lado);
        sy += 0.012f * sinf(s_t * 2.2f + (float)i); sx = 2 - sy;
        if (t >= 0) {
            float ap = campana(tramo01(t, 0, 0.3f)), hop = campana(tramo01(t, 0.88f, 1.25f)), pl = campana(tramo01(t, 1.2f, 1.45f));
            sy *= 1 - 0.1f * ap + 0.08f * hop - 0.1f * pl; sx *= 1 + 0.08f * ap - 0.05f * hop + 0.09f * pl; dy = -20 * hop;
            if (t < 0.9f) { k->boca = 0.35f + 0.65f * campana(tramo01(t, 0.05f, 0.95f)); k->my = -1; k->mx = 0; k->abre = 1; k->mareo = 0; }
            else if (t < 1.7f) { k->sonrisa = 1.3f; k->abre = 0; }
        }
        if (s_quita[i] >= 0 && s_quita[i] < 1.2f) { k->boca = 0.45f; k->abre = 1; k->mx = sinf(s_quita[i] * 14); gir += 0.05f * sinf(s_quita[i] * 24) * (1 - s_quita[i] / 1.2f); }
        if (solo_ojos) { k->abre = s_plomos_t > 1.9f && s_plomos_t < 2.03f ? 0 : 1; k->mareo = 0; k->my = -0.6f; k->mx = (1 - (float)i) * 0.8f; }
        lz_guarda(); lz_mueve(X[i], 370);
        if (!solo_ojos) { lz_empieza(); lz_elipse(4, 2, 48 * sx, 8); lz_grano_radial(TINTA, 4, 2, 48, 0.95f, 0.25f); }
        lz_mueve(0, dy); lz_gira(gir); lz_escala(sx, sy);
        static const float BX[3] = { -9, -6, 0 };
        float ys = i == 0 ? -7 - 98 * v.nivel : (i == 1 ? -8 - 101 * v.nivel : -70 - 55 * v.nivel);
        static const rgb_t CH[3] = { MOSTAZA, 0x8A3F1FU, VINO_C }, CB[3] = { 0xFFE9A8U, 0xD08A54U, VINO_L };
        if (i == 0) jarra(&v); else if (i == 1) cubata(&v); else vino(&v);
        if (!solo_ojos && t >= 0) { /* el chorro, por delante del borde y detrás de nada */
            chorro(BX[i], ys, t, CH[i], CB[i]); salpica(BX[i], ys, t, CH[i]);
            if (t <= 0.9f) cara(i == 0 ? -9 : 0, cara_y(i, v.nivel), k, false);
        }
        lz_recupera();
    }
}

static void etiquetas(void)
{
    static const float X[3] = { 70, 205, 341 }, G[3] = { -0.05f, 0.025f, 0.06f };
    for (int i = 0; i < 3; i++) {
        char b[8]; int n = copas_cuenta(&s_c, i); snprintf(b, sizeof b, "%d", n);
        float e = 1 + 0.28f * campana(tramo01(s_num_t[i], 0.55f, 0.95f));
        lz_guarda(); lz_mueve(X[i], 407); lz_gira(G[i]); lz_escala(e, e);
        lz_empieza(); lz_caja(-37, -22, 78, 50, 9); lz_rellena(TINTA, 0.45f);
        lz_empieza(); lz_caja(-39, -25, 78, 50, 9); lz_rellena(CREMA, 1);
        lz_empieza(); lz_caja(-39, 14, 78, 11, 5); lz_rellena(C_BEBIDA[i], 1);
        lz_texto(b, 0, 8, 42, 0, TINTA, n ? 1 : 0.45f, 0);
        lz_recupera();
    }
}

static void cinta(const char *t, float x, float y, float tam, float k) /* mensaje sobre una tira de papel */
{
    tam = lz_texto_cabe(t, tam, 332);
    float w = (lz_texto_ancho(t, tam) + 46) * k, h = 50;
    if (w < 20) return;
    lz_guarda(); lz_mueve(x, y); lz_gira(-0.018f);
    lz_empieza(); lz_a(-w / 2 - 14, -h / 2 + 9); lz_l(w / 2 + 14, -h / 2 + 9); lz_l(w / 2 + 4, 9); lz_l(w / 2 + 14, h / 2 + 7); lz_l(-w / 2 - 14, h / 2 + 7); lz_l(-w / 2 - 4, 9); lz_rellena(TINTA, 0.6f);
    lz_empieza(); lz_a(-w / 2, -h / 2); lz_l(w / 2, -h / 2 - 1); lz_l(w / 2 - 2, h / 2); lz_l(-w / 2 + 1, h / 2 + 1); lz_rellena(CREMA, 1);
    if (k > 0.8f) lz_texto(t, 0, tam * 0.35f, tam, 0, TINTA, tramo01(k, 0.8f, 1), 0.7f);
    lz_recupera();
}

static void ola_de_agua(void)
{
    if (s_agua_t < 0 || s_agua_t > 1.7f) return;
    float a = campana(s_agua_t / 1.7f), y = 520 - 330 * a;
    for (int c = 0; c < 2; c++) {
        lz_empieza(); lz_a(-10, 520);
        for (int i = 0; i <= 14; i++) { float x = -10 + 430.0f * (float)i / 14; lz_l(x, y - 16 * (float)(1 - c) + 11 * sinf(x * 0.028f + s_t * (c ? 7.0f : -5.0f))); }
        lz_l(420, 520); lz_rellena(c ? AZUL : AZUL_O, c ? 0.55f : 0.7f);
    }
    lz_empieza();
    for (int i = 0; i < 12; i++) { float f = fmodf(s_agua_t * 0.9f + (float)i * 0.23f, 1), r = 3 + (float)(i % 4) * 1.6f; lz_elipse(20 + (float)((i * 97) % 370), y + 20 + (1 - f) * 260, r, r); }
    lz_rellena(0xFFFFFFU, 0.6f);
}

static void pantalla_cuenta(int64_t ahora)
{
    const int tot = total(), tope = s_c.tope; char b[40];
    const bool negro = s_plomos_t >= 0.95f && s_plomos_t < 2.7f;
    rgb_t col[COPAS_TOPE_MAX]; float on[COPAS_TOPE_MAX];
    colores(col, 0);
    for (int i = 0; i < COPAS_TOPE_MAX; i++) {
        on[i] = s_bomb[i];
        if (s_tope_t >= 0.95f && s_tope_t < 4.0f) on[i] = 0.35f + 0.65f * (0.5f + 0.5f * sinf(s_tope_t * 9 - (float)i * 1.2f));
        if (s_plomos_t >= 0 && s_plomos_t < 0.95f) on[i] = s_plomos_t > 0.5f ? (sinf(s_plomos_t * 60 + (float)i) > 0 ? 1.0f : 0.1f) : 1.0f;
        else if (tot > tope && s_plomos_t < 0) on[i] = i == tope / 2 && (sinf(s_t * 13) + sinf(s_t * 7.3f) > 0.4f) ? 0.8f : 0;
        else if (s_plomos_t >= 0.95f) on[i] = i == tope / 2 && s_plomos_t > 2.7f && sinf(s_t * 17) > 0.2f ? 0.7f : 0;
    }
    if (negro) {
        lz_fondo(0x050609U); personajes(true);
        if (s_plomos_t < 1.7f) { /* chispas */
            float x, y; sitio(tope / 2, tope, &x, &y); float f = tramo01(s_plomos_t, 0.95f, 1.7f);
            lz_empieza(); for (int i = 0; i < 14; i++) { float a = (float)i * 0.45f, d0 = 15 + 70 * f, d1 = d0 + 22 * (1 - f); float g = 60 * f * f; lz_a(x + d0 * cosf(a), y + 20 + d0 * sinf(a) + g); lz_l(x + d1 * cosf(a), y + 20 + d1 * sinf(a) + g); }
            lz_trazo(4.5f * (1 - f) + 1, MOSTAZA, 1, false);
        }
        snprintf(b, sizeof b, "+%d", tot - tope);
        float e = rebote(tramo01(s_plomos_t, 1.05f, 1.4f)); if (e > 0.05f) lz_texto(b, 205, 188, 110 * e, 0, BERMELL, 1, 1);
        return;
    }
    /* total y tope */
    snprintf(b, sizeof b, "%d", tot);
    float e = 1 + 0.25f * campana(tramo01(s_num_t[3], 0, 0.4f)), xt = tot > 9 ? 158.0f : 166.0f;
    lz_guarda(); lz_mueve(xt, 82); lz_escala(e, e);
    lz_texto(b, 3, 4, 96, 0, s_pal.sombra, 1, 0.6f); lz_texto(b, 0, 0, 96, 0, s_pal.texto, 1, 0.6f); lz_recupera();
    lz_guarda(); lz_mueve(tot > 9 ? 222.0f : 208.0f, 53); lz_gira(0.05f + 0.03f * sinf(s_t * 1.2f));
    lz_empieza(); lz_a(0, 0); lz_l(17, -21); lz_l(112, -21); lz_l(112, 21); lz_l(17, 21); lz_rellena(CREMA, 1); lz_trazo(5, CREMA, 1, true);
    lz_empieza(); lz_elipse(13, 0, 4.5f, 4.5f); lz_rellena(s_pal.pared, 1);
    snprintf(b, sizeof b, "tope %d", tope); lz_texto(b, 66, 10, lz_texto_cabe(b, 29, 88), 0, TINTA, 1, 0); lz_recupera();

    guirnalda(tope, on, col, tot > tope ? 1.0f : 0.0f);
    /* chispa que sube del vaso a su bombilla */
    for (int i = 0; i < 3; i++) if (s_serv[i] > 0.5f && s_serv[i] < 0.98f && tot <= tope) {
        static const float X[3] = { 62, 205, 341 }; float x, y, f = suave(tramo01(s_serv[i], 0.5f, 0.98f)); sitio(tot - 1, tope, &x, &y); y += 20;
        lz_empieza(); for (int j = 0; j < 5; j++) { float g = acota(f - 0.07f * (float)j, 0, 1), q = 7.5f - 1.3f * (float)j; lz_elipse(X[i] + (x - X[i]) * g + 26 * campana(g) * (i == 2 ? 1.0f : -1.0f), 250 + (y - 250) * g, q, q); }
        lz_rellena(C_BEBIDA[i], 1);
    }
    personajes(false);
    etiquetas();
    /* mensaje, o cuánto hace de la última */
    if (s_msj_t < s_msj_dur) cinta(s_msj, 205, 178, 33, suave(tramo01(s_msj_t, 0, 0.22f)) * (1 - suave(tramo01(s_msj_t, s_msj_dur - 0.2f, s_msj_dur))));
    else {
        const bool turno = tot >= tope && fmodf(s_t, 10) > 6; /* se turna con el aviso */
        if (turno && tot == tope) snprintf(b, sizeof b, "Este era tu tope");
        else if (turno) snprintf(b, sizeof b, "%d por encima del tope", tot - tope);
        else hace(ahora, b, sizeof b);
        lz_texto(b, 205, 188, lz_texto_cabe(b, 31, 350), 0, s_pal.texto, tramo01(s_msj_t, s_msj_dur, s_msj_dur + 0.25f), 0); }
    /* abajo: deshacer y agua */
    const bool sed = copas_desde_agua(&s_c) >= 2 && tot > 0; const float pul = sed ? 0.5f + 0.5f * sinf(s_t * 4) : 0;
    float p0 = campana(tramo01(s_pulsa_t[0], 0, 0.3f)), p1 = campana(tramo01(s_pulsa_t[1], 0, 0.3f));
    if (s_fila != F_NORMAL) {
        const char *m = s_fila == F_VISTA ? "Azul otra vez y apuntas" : "Me duermo. Azul dos veces";
        lz_empieza(); lz_caja(24, 440, 362, 46, 23); lz_rellena(0x2F8FD0, 1);
        lz_texto(m, 205, 473, lz_texto_cabe(m, 28, 330), 0, TINTA, 1, 0);
        return;
    }
    const float vivo = s_c.n ? 1.0f : 0.4f;
    lz_empieza(); lz_a(207, 448); lz_l(207, 490); lz_trazo(3, s_pal.borde, 0.4f, false);
    if (p0 > 0) { lz_empieza(); lz_caja(34, 440, 164, 50, 22); lz_rellena(CREMA, 0.35f * p0); }
    lz_empieza(); lz_a(44, 462); lz_l(57, 462); lz_c(73, 462, 73, 479, 57, 479); lz_l(51, 479); lz_a(52, 453); lz_l(43, 462); lz_l(52, 471); lz_trazo(5, CREMA, vivo, false);
    lz_texto("Deshacer", 79, 474, 26, -1, CREMA, vivo, 0);
    if (sed) { lz_guarda(); lz_mueve(283, 465); lz_escala(1 + 0.03f * pul, 1 + 0.03f * pul); lz_empieza(); lz_caja(-66, -25, 134, 50, 24); lz_rellena(lz_mezcla(AZUL_O, AZUL, 0.25f + 0.5f * pul), 1); lz_recupera(); }
    if (p1 > 0) { lz_empieza(); lz_caja(217, 440, 134, 50, 24); lz_rellena(AZUL, 0.6f * p1); }
    gota(236, 467, 10 + 2 * pul, sed ? 0xFFFFFFU : AZUL);
    snprintf(b, sizeof b, "Agua %d", copas_cuenta(&s_c, AGUA)); lz_texto(b, 254, 474, lz_texto_cabe(b, 26, 86), -1, sed ? 0x0D2A36U : CREMA, 1, 0);
    ola_de_agua();
}

static void pantalla_tope(void)
{
    char b[24]; float on[COPAS_TOPE_MAX]; rgb_t col[COPAS_TOPE_MAX];
    static const rgb_t R[3] = { MOSTAZA, LIMA, VINO_L };
    for (int i = 0; i < COPAS_TOPE_MAX; i++) { col[i] = R[i % 3]; on[i] = 0.55f + 0.45f * sinf(s_t * 2.2f - (float)i * 0.9f); }
    lz_texto("¿Cuántas hoy?", 205, 66, 33, 0, s_pal.texto, 1, 0.6f);
    guirnalda(s_tope_nuevo, on, col, 0);
    snprintf(b, sizeof b, "%d", s_tope_nuevo);
    float e = 1 + 0.16f * campana(tramo01(s_num_tope_t, 0, 0.25f));
    lz_guarda(); lz_mueve(205, 290); lz_escala(e, e);
    lz_texto(b, 5, 6, 180, 0, s_pal.sombra, 1, 0.5f); lz_texto(b, 0, 0, 180, 0, CREMA, 1, 0.5f); lz_recupera();
    for (int i = 0; i < 2; i++) {
        float x = i ? 345.0f : 65.0f; bool puede = i ? s_tope_nuevo < COPAS_TOPE_MAX : s_tope_nuevo > COPAS_TOPE_MIN;
        lz_empieza(); lz_elipse(x + 3, 232, 42, 42); lz_rellena(TINTA, 0.5f);
        lz_empieza(); lz_elipse(x, 227, 42, 42); lz_rellena(puede ? CREMA : s_pal.motivo, 1);
        lz_empieza(); lz_a(x - 18, 227); lz_l(x + 18, 227); if (i) { lz_a(x, 209); lz_l(x, 245); } lz_trazo(10, TINTA, 1, false);
    }
    boton(85, 366, 240, 62, s_c.empezada ? "Listo" : "Empezar", 36, CREMA, TINTA);
    if (s_c.empezada) lz_texto("Empezar de cero", 205, 475, 29, 0, CREMA, 1, 0);
    else lz_texto("Luego se cambia", 205, 472, 27, 0, CREMA, 0.85f, 0);
}

static void pantalla_borrar(void)
{
    char b[48]; int n = total(), a = copas_cuenta(&s_c, AGUA);
    lz_texto("¿Empezar", 205, 90, 46, 0, CREMA, 1, 0.6f); lz_texto("de cero?", 205, 136, 46, 0, CREMA, 1, 0.6f);
    if (a) snprintf(b, sizeof b, "Se borran %d %s y %d %s", n, n == 1 ? "copa" : "copas", a, a == 1 ? "agua" : "aguas");
    else snprintf(b, sizeof b, n == 1 ? "Se borra %d copa" : "Se borran %d copas", n);
    lz_texto(b, 205, 190, lz_texto_cabe(b, 30, 370), 0, CREMA, 1, 0);
    boton(55, 238, 300, 76, "No, seguir", 38, CREMA, TINTA);
    boton(85, 362, 240, 66, "Sí, borrar", 33, TINTA, CREMA);
}

/* ---------------- Bucle ---------------- */
void app_inicia(uint16_t *fondo, const char *guardado)
{
    lz_init(); s_fondo = fondo; s_fondo_ok = false; memset(&s_sal, 0, sizeof s_sal);
    if (!copas_lee(&s_c, guardado)) copas_vacia(&s_c, COPAS_TOPE_INI);
    for (int i = 0; i < 3; i++) { s_serv[i] = s_quita[i] = -1; s_nivel[i] = 0; }
    for (int i = 0; i < COPAS_TOPE_MAX; i++) s_bomb[i] = 0;
    for (int i = 0; i < 4; i++) s_num_t[i] = 9;
    s_pulsa_t[0] = s_pulsa_t[1] = 9; s_agua_t = s_plomos_t = s_tope_t = -1; s_num_tope_t = 9;
    s_msj_t = 99; s_msj_dur = 0; s_mood = -1; s_mood_t = 1; s_led_t = -1; s_fresco = 0; s_bloqueo = s_bloqueo_d = 0; s_t = 0;
    s_tope_nuevo = s_c.tope; s_pant = s_c.empezada ? P_CUENTA : P_TOPE; s_pant_t = 0;
}
void app_avisa(const char *m) { mensaje(m, 4); }
const copas_t *app_cuenta(void) { return &s_c; }
salida_t app_salida(void) { salida_t r = s_sal; memset(&s_sal, 0, sizeof s_sal); return r; }

static void avanza(float *t, float dt, float fin) { if (*t >= 0) { *t += dt; if (*t > fin) *t = -1; } }

bool app_cuadro(uint16_t *px, float dt, int64_t ahora)
{
    if (dt > 0.1f) dt = 0.1f;
    s_t += dt; if (s_t > 3600) s_t -= 3600;
    const int tot = total();
    s_pant_t += dt; s_msj_t += dt; s_num_tope_t += dt; if (s_bloqueo > 0) s_bloqueo -= dt; if (s_bloqueo_d > 0) s_bloqueo_d -= dt; if (s_fresco > 0) s_fresco -= dt;
    for (int i = 0; i < 4; i++) s_num_t[i] += dt;
    s_pulsa_t[0] += dt; s_pulsa_t[1] += dt;
    avanza(&s_agua_t, dt, 1.7f); avanza(&s_plomos_t, dt, 3.6f); avanza(&s_tope_t, dt, 4.0f);
    bool vivo = s_agua_t >= 0 || s_plomos_t >= 0 || s_tope_t >= 0 || s_pant_t < 0.5f || s_msj_t < s_msj_dur + 0.3f || s_num_tope_t < 0.3f || s_pulsa_t[0] < 0.3f;

    for (int i = 0; i < 3; i++) {
        avanza(&s_serv[i], dt, 1.7f); avanza(&s_quita[i], dt, 1.2f);
        float obj = 0; int64_t h = copas_hora_de(&s_c, i);
        if (copas_cuenta(&s_c, i) > 0) obj = h < 0 || ahora < 0 ? 0.6f : acota(1 - (float)(ahora - h) / 1800.0f, 0.12f, 1); /* se la va bebiendo en media hora */
        if (s_serv[i] >= 0) { s_nivel[i] = s_serv_ini[i] + (1 - s_serv_ini[i]) * suave(tramo01(s_serv[i], 0.18f, 0.85f)); vivo = true; }
        else { float d = obj - s_nivel[i], m = dt * 1.3f; s_nivel[i] += acota(d, -m, m); if (fabsf(d) > 0.02f) vivo = true; }
        if (s_quita[i] >= 0) vivo = true;
    }
    bool sirviendo = s_serv[0] >= 0 || s_serv[1] >= 0 || s_serv[2] >= 0;
    for (int i = 0; i < COPAS_TOPE_MAX; i++) {
        float o = i < tot && tot <= s_c.tope ? 1 : 0;
        for (int j = 0; j < 3; j++) if (s_serv[j] >= 0 && s_serv[j] < 0.95f && i == tot - 1) o = 0;
        s_bomb[i] += acota(o - s_bomb[i], -dt * 4, dt * 5);
    }
    /* luz del LED */
    if (s_led_t >= 0) {
        static int ult = -1; s_led_t += dt; int q; uint8_t r = 0, g = 0, b = 0;
        if (s_led_modo < 10) { q = s_led_t < 0.9f; if (q) { rgb_t c = C_BEBIDA[s_led_modo]; r = (uint8_t)(((c >> 16) & 255) * 2 / 3); g = (uint8_t)(((c >> 8) & 255) / 3); b = (uint8_t)((c & 255) / 3); } }
        else if (s_led_modo == 10) { q = s_led_t < 6; if (q) { r = 255; g = 90; } }
        else { q = s_led_t < 6 ? 2 + (int)(s_led_t * 5) % 2 : 0; if (q == 3) r = 255; }
        if (q != ult || s_led_t <= dt) { led(r, g, b); ult = q; }
        if (q == 0) { s_led_t = -1; ult = -1; }
    }
    /* color del ambiente */
    int mood = s_pant == P_TOPE ? M_CALMA : (s_pant == P_BORRAR ? M_TOPE : mood_de(tot, s_c.tope));
    if (s_pant == P_CUENTA && sirviendo) for (int j = 0; j < 3; j++) if (s_serv[j] >= 0 && s_serv[j] < 0.75f && s_mood >= 0) mood = s_mood;
    if (mood != s_mood) { s_pal_a = s_mood < 0 ? PAL[mood] : s_pal; s_mood_t = s_mood < 0 || s_pant_t < 0.1f ? 1 : 0; s_mood = mood; s_fondo_ok = false; }
    if (s_mood_t < 1 || !s_fondo_ok) {
        s_mood_t = acota(s_mood_t + dt * 2.2f, 0, 1);
        const rgb_t *a = (const rgb_t *)&s_pal_a, *z = (const rgb_t *)&PAL[s_mood]; rgb_t *d = (rgb_t *)&s_pal;
        for (unsigned i = 0; i < sizeof(paleta_t) / sizeof(rgb_t); i++) d[i] = lz_mezcla(a[i], z[i], s_mood_t);
        pinta_fondo(); s_fondo_ok = true; vivo = true;
    }
    lz_destino(px); lz_identidad(); lz_recorte(0, 0, LZ_W, LZ_H);
    memcpy(px, s_fondo, (size_t)LZ_W * LZ_H * 2);
    if (s_pant == P_CUENTA) pantalla_cuenta(ahora);
    else if (s_pant == P_TOPE) pantalla_tope();
    else pantalla_borrar();
    return vivo;
}
