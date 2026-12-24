/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lienzo.h"
#include "letras.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PTS  2600
#define MAX_CONT 420
#define MAX_ARI  5000
#define PI_F     3.14159265f

typedef struct { float a, b, c, d, e, f; } mat_t;
typedef struct { float x0, y0, x1, y1; float dir; int sig; } arista_t;

static uint16_t *s_px;
static int       s_rx0, s_ry0, s_rx1 = LZ_W, s_ry1 = LZ_H;
static mat_t     s_m = { 1, 0, 0, 1, 0, 0 };
static mat_t     s_pila[16];
static int       s_np;
static float    *s_x, *s_y;
static int       s_n;
static int       s_ini[MAX_CONT + 1];
static int       s_nc;
static arista_t *s_ari;
static int       s_na;
static int       s_cubo[LZ_H];
static float     s_acc[LZ_W + 4];
static uint8_t   s_ruido[64 * 64];

typedef struct {
    uint16_t c; int alfa; int modo; /* 0 liso, 1 grano lineal, 2 grano radial */
    float ax, ay, k; float cx, cy, ir2, v0, dv; int ox, oy;
} pintura_t;

static inline uint16_t a565(rgb_t c)
{
    return (uint16_t)(((c >> 8) & 0xF800U) | ((c >> 5) & 0x07E0U) | ((c >> 3) & 0x1FU));
}
static inline float acota(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

void lz_init(void)
{
    uint32_t s = 2463534242U;
    /* Fuera de la memoria interna, que en el Kode es escasa: malloc manda lo grande a la PSRAM. */
    s_x = malloc(MAX_PTS * sizeof(float)); s_y = malloc(MAX_PTS * sizeof(float));
    s_ari = malloc(MAX_ARI * sizeof(arista_t));
    if (!s_x || !s_y || !s_ari) abort();
    for (int i = 0; i < 64 * 64; i++) { s ^= s << 13; s ^= s >> 17; s ^= s << 5; s_ruido[i] = (uint8_t)(s >> 11); }
}
void lz_destino(uint16_t *px) { s_px = px; }
void lz_recorte(int x0, int y0, int x1, int y1)
{
    s_rx0 = x0 < 0 ? 0 : x0; s_ry0 = y0 < 0 ? 0 : y0;
    s_rx1 = x1 > LZ_W ? LZ_W : x1; s_ry1 = y1 > LZ_H ? LZ_H : y1;
}
rgb_t lz_mezcla(rgb_t a, rgb_t b, float t)
{
    t = acota(t, 0, 1);
    int k = (int)(t * 256.0f), r = 0;
    for (int d = 0; d <= 16; d += 8) {
        int p = (int)((a >> d) & 255U), q = (int)((b >> d) & 255U);
        r |= (p + (((q - p) * k) >> 8)) << d;
    }
    return (rgb_t)r;
}

void lz_guarda(void)    { if (s_np < 16) s_pila[s_np++] = s_m; }
void lz_recupera(void)  { if (s_np > 0) s_m = s_pila[--s_np]; }
void lz_identidad(void) { s_m = (mat_t){ 1, 0, 0, 1, 0, 0 }; s_np = 0; }
void lz_mueve(float x, float y) { s_m.e += s_m.a * x + s_m.c * y; s_m.f += s_m.b * x + s_m.d * y; }
void lz_escala(float x, float y) { s_m.a *= x; s_m.b *= x; s_m.c *= y; s_m.d *= y; }
void lz_gira(float r)
{
    float c = cosf(r), s = sinf(r); mat_t m = s_m;
    s_m.a = m.a * c + m.c * s;  s_m.b = m.b * c + m.d * s;
    s_m.c = m.c * c - m.a * s;  s_m.d = m.d * c - m.b * s;
}
void lz_punto(float x, float y, float *ox, float *oy)
{
    *ox = s_m.a * x + s_m.c * y + s_m.e; *oy = s_m.b * x + s_m.d * y + s_m.f;
}

/* ---- Trazado (los puntos se guardan ya transformados) ---- */
static float s_ux, s_uy; /* último punto, sin transformar */
void lz_empieza(void) { s_n = 0; s_nc = 0; s_ini[0] = 0; }
static void pon(float x, float y)
{
    if (s_n < MAX_PTS) { lz_punto(x, y, &s_x[s_n], &s_y[s_n]); s_n++; s_ini[s_nc] = s_n; }
}
void lz_a(float x, float y)
{
    if (s_nc < MAX_CONT && (s_nc == 0 || s_ini[s_nc] > s_ini[s_nc - 1])) { s_nc++; }
    s_ini[s_nc] = s_n; pon(x, y); s_ux = x; s_uy = y;
}
void lz_l(float x, float y) { pon(x, y); s_ux = x; s_uy = y; }
static int pasos(float largo)
{
    float e = sqrtf(fabsf(s_m.a * s_m.d - s_m.b * s_m.c));
    int n = (int)(1.6f + sqrtf(largo * e) * 0.62f);
    return n < 2 ? 2 : (n > 28 ? 28 : n);
}
void lz_q(float cx, float cy, float x, float y)
{
    float x0 = s_ux, y0 = s_uy;
    int n = pasos(hypotf(cx - x0, cy - y0) + hypotf(x - cx, y - cy));
    for (int i = 1; i <= n; i++) {
        float t = (float)i / (float)n, u = 1 - t;
        pon(u * u * x0 + 2 * u * t * cx + t * t * x, u * u * y0 + 2 * u * t * cy + t * t * y);
    }
    s_ux = x; s_uy = y;
}
void lz_c(float ax, float ay, float bx, float by, float x, float y)
{
    float x0 = s_ux, y0 = s_uy;
    int n = pasos(hypotf(ax - x0, ay - y0) + hypotf(bx - ax, by - ay) + hypotf(x - bx, y - by));
    for (int i = 1; i <= n; i++) {
        float t = (float)i / (float)n, u = 1 - t;
        float p = u * u * u, q = 3 * u * u * t, r = 3 * u * t * t, s = t * t * t;
        pon(p * x0 + q * ax + r * bx + s * x, p * y0 + q * ay + r * by + s * y);
    }
    s_ux = x; s_uy = y;
}
void lz_elipse(float cx, float cy, float rx, float ry)
{
    int n = pasos(3.1f * (rx + ry)) * 2;
    if (n < 8) n = 8;
    lz_a(cx + rx, cy);
    for (int i = 1; i < n; i++) { float a = 2 * PI_F * (float)i / (float)n; pon(cx + rx * cosf(a), cy + ry * sinf(a)); }
}
void lz_caja(float x, float y, float w, float h, float r)
{
    const float k = 0.45f * r;
    lz_a(x + r, y); lz_l(x + w - r, y); lz_c(x + w - k, y, x + w, y + k, x + w, y + r);
    lz_l(x + w, y + h - r); lz_c(x + w, y + h - k, x + w - k, y + h, x + w - r, y + h);
    lz_l(x + r, y + h); lz_c(x + k, y + h, x, y + h - k, x, y + h - r);
    lz_l(x, y + r); lz_c(x, y + k, x + k, y, x + r, y);
}
static void tramo(const float *p0, const float *p1, const float *p2, const float *p3)
{
    lz_c(p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6,
         p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6, p2[0], p2[1]);
}
void lz_mancha(const float *v, int n)
{
    lz_a(v[0], v[1]);
    for (int i = 0; i < n; i++)
        tramo(&v[2 * ((i + n - 1) % n)], &v[2 * i], &v[2 * ((i + 1) % n)], &v[2 * ((i + 2) % n)]);
}
void lz_curva(const float *v, int n)
{
    lz_a(v[0], v[1]);
    for (int i = 0; i < n - 1; i++)
        tramo(&v[2 * (i ? i - 1 : 0)], &v[2 * i], &v[2 * (i + 1)], &v[2 * (i + 2 < n ? i + 2 : n - 1)]);
}

/* ---- Relleno por líneas con cobertura exacta ---- */
static void arista(float x0, float y0, float x1, float y1)
{
    float dir = 1;
    if (y0 == y1 || s_na >= MAX_ARI) return;
    if (y0 > y1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; dir = -1; }
    if (y1 <= (float)s_ry0 || y0 >= (float)s_ry1) return;
    int f = (int)floorf(y0); if (f < s_ry0) f = s_ry0;
    s_ari[s_na] = (arista_t){ x0, y0, x1, y1, dir, s_cubo[f] };
    s_cubo[f] = s_na++;
}

static inline void acumula(float x0, float x1, float dy) /* tramo dentro de una fila */
{
    const float iz = (float)s_rx0, de = (float)s_rx1;
    if (x0 > x1) { float t = x0; x0 = x1; x1 = t; }
    if (x1 <= iz) { s_acc[s_rx0] += dy; return; }
    if (x0 >= de) return;
    if (x0 < iz || x1 > de) { /* recorte lateral por trozos */
        float an = x1 - x0;
        if (x0 < iz) { float d = dy * (iz - x0) / an; s_acc[s_rx0] += d; dy -= d; an = x1 - iz; x0 = iz; }
        if (x1 > de) { dy *= (de - x0) / an; x1 = de - 0.001f; }
    }
    int i0 = (int)x0, i1 = (int)x1;
    if (i0 == i1) {
        float m = 0.5f * (x0 + x1) - (float)i0;
        s_acc[i0] += dy * (1 - m); s_acc[i0 + 1] += dy * m;
    } else {
        float p = dy / (x1 - x0), prev = 0;
        for (int i = i0; i <= i1; i++) {
            float a = i == i0 ? x0 : (float)i, b = i == i1 ? x1 : (float)(i + 1);
            float d = p * (b - a), m = 0.5f * (a + b) - (float)i;
            s_acc[i] += d * (1 - m) + prev; prev = d * m;
        }
        s_acc[i1 + 1] += prev;
    }
}

static inline uint16_t funde(uint16_t f, uint32_t cx, int a) /* a: 0..32 */
{
    uint32_t g = ((uint32_t)f | ((uint32_t)f << 16)) & 0x07E0F81FU;
    g = (g + (((cx - g) * (uint32_t)a) >> 5)) & 0x07E0F81FU;
    return (uint16_t)(g | (g >> 16));
}

static void vuelca(const pintura_t *p)
{
    int activa = -1;
    const uint32_t cx = ((uint32_t)p->c | ((uint32_t)p->c << 16)) & 0x07E0F81FU;
    for (int y = s_ry0; y < s_ry1; y++) {
        for (int i = s_cubo[y]; i >= 0;) { int s = s_ari[i].sig; s_ari[i].sig = activa; activa = i; i = s; }
        if (activa < 0) continue;
        float mn = 1e9f, mx = -1e9f; int *enl = &activa; const float ya = (float)y, yb = ya + 1;
        while (*enl >= 0) {
            arista_t *e = &s_ari[*enl];
            float t0 = e->y0 > ya ? e->y0 : ya, t1 = e->y1 < yb ? e->y1 : yb;
            float k = (e->x1 - e->x0) / (e->y1 - e->y0);
            float xa = e->x0 + (t0 - e->y0) * k, xb = e->x0 + (t1 - e->y0) * k;
            if (t1 > t0) {
                acumula(xa, xb, (t1 - t0) * e->dir);
                if (xa < mn) mn = xa;
                if (xb < mn) mn = xb;
                if (xa > mx) mx = xa;
                if (xb > mx) mx = xb;
            }
            if (e->y1 <= yb) *enl = e->sig; else enl = &e->sig;
        }
        if (mn > mx) continue;
        int i0 = (int)acota(mn, (float)s_rx0, (float)s_rx1), i1 = (int)acota(mx + 2, (float)s_rx0, (float)s_rx1);
        uint16_t *fila = s_px + y * LZ_W; float suma = 0;
        /* Por tramos: donde no hay borde la cobertura no cambia, y ahí va lo gordo de los píxeles. */
        for (int i = i0; i < i1;) {
            suma += s_acc[i]; s_acc[i] = 0;
            int f = i + 1; while (f < i1 && s_acc[f] == 0) f++;
            float c = fabsf(suma); int a = c >= 1 ? p->alfa : (int)(c * (float)p->alfa + 0.5f);
            if (a <= 0) { i = f; continue; }
            if (p->modo == 0) {
                if (a >= 32) for (; i < f; i++) fila[i] = p->c;
                else for (; i < f; i++) fila[i] = funde(fila[i], cx, a);
                continue;
            }
            const uint8_t *const ruido = &s_ruido[((y - p->oy) & 63) << 6];
            const float dy = (float)y - p->cy, dy2 = dy * dy, ky = p->ay * (float)y;
            for (; i < f; i++) {
                float v;
                if (p->modo == 1) v = p->ax * (float)i + ky + p->k;
                else { float dx = (float)i - p->cx, q = (dx * dx + dy2) * p->ir2; v = p->v0 + p->dv * (q > 1 ? 1 : q); }
                if ((float)ruido[(i - p->ox) & 63] >= v * 255.0f) continue;
                fila[i] = a >= 32 ? p->c : funde(fila[i], cx, a);
            }
        }
        for (int i = i1; i < i1 + 2 && i < LZ_W + 4; i++) s_acc[i] = 0;
        s_acc[s_rx0] = 0;
    }
}

static void prepara(void)
{
    s_na = 0;
    for (int y = s_ry0; y < s_ry1; y++) s_cubo[y] = -1;
}
static void contorno_relleno(void)
{
    prepara();
    for (int c = 1; c <= s_nc; c++) {
        int a = s_ini[c - 1], b = s_ini[c];
        for (int i = a; i < b; i++) { int j = i + 1 < b ? i + 1 : a; arista(s_x[i], s_y[i], s_x[j], s_y[j]); }
    }
}
static int alfa32(float a) { return (int)(acota(a, 0, 1) * 32.0f + 0.5f); }

void lz_rellena(rgb_t c, float alfa)
{
    pintura_t p = { .c = a565(c), .alfa = alfa32(alfa) };
    if (p.alfa == 0) return;
    contorno_relleno(); vuelca(&p);
}
void lz_grano(rgb_t c, float x0, float y0, float v0, float x1, float y1, float v1)
{
    float ax, ay, bx, by; lz_punto(x0, y0, &ax, &ay); lz_punto(x1, y1, &bx, &by);
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy; if (l2 < 0.01f) return;
    float q = (v1 - v0) / l2;
    pintura_t p = { .c = a565(c), .alfa = 32, .modo = 1, .ax = dx * q, .ay = dy * q,
                    .k = v0 - (ax * dx + ay * dy) * q, .ox = (int)s_m.e, .oy = (int)s_m.f };
    contorno_relleno(); vuelca(&p);
}
void lz_grano_radial(rgb_t c, float cx, float cy, float r, float v0, float v1)
{
    float x, y; lz_punto(cx, cy, &x, &y); r *= sqrtf(fabsf(s_m.a * s_m.d - s_m.b * s_m.c));
    pintura_t p = { .c = a565(c), .alfa = 32, .modo = 2, .cx = x, .cy = y, .ir2 = 1 / (r * r + 0.01f),
                    .v0 = v0, .dv = v1 - v0, .ox = (int)s_m.e, .oy = (int)s_m.f };
    contorno_relleno(); vuelca(&p);
}

static void redondel(float x, float y, float r)
{
    int n = r < 2.5f ? 8 : (r < 6 ? 12 : 18); float px = x + r, py = y;
    for (int i = 1; i <= n; i++) {
        float a = 2 * PI_F * (float)i / (float)n, qx = i == n ? x + r : x + r * cosf(a), qy = i == n ? y : y + r * sinf(a);
        arista(px, py, qx, qy); px = qx; py = qy;
    }
}
void lz_trazo(float ancho, rgb_t c, float alfa, bool cerrado)
{
    pintura_t p = { .c = a565(c), .alfa = alfa32(alfa) };
    if (p.alfa == 0) return;
    const float r = 0.5f * ancho * sqrtf(fabsf(s_m.a * s_m.d - s_m.b * s_m.c));
    prepara();
    for (int k = 1; k <= s_nc; k++) {
        int a = s_ini[k - 1], n = s_ini[k] - a, m = cerrado ? n : n - 1; float pdx = 0, pdy = 0; bool hay = false;
        if (n < 1) continue;
        redondel(s_x[a], s_y[a], r);
        for (int i = 0; i < m; i++) {
            float x0 = s_x[a + i], y0 = s_y[a + i], x1 = s_x[a + (i + 1) % n], y1 = s_y[a + (i + 1) % n];
            float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
            if (l < 0.02f) continue;
            dx /= l; dy /= l;
            float nx = -dy * r, ny = dx * r;
            arista(x0 - nx, y0 - ny, x1 - nx, y1 - ny); arista(x1 - nx, y1 - ny, x1 + nx, y1 + ny);
            arista(x1 + nx, y1 + ny, x0 + nx, y0 + ny); arista(x0 + nx, y0 + ny, x0 - nx, y0 - ny);
            if (hay && i > 0) {
                float cr = pdx * dy - pdy * dx, pe = pdx * dx + pdy * dy;
                if (pe < 0.9f) redondel(x0, y0, r);
                else { /* cuña en el lado de fuera, girando en el mismo sentido */
                    float ax = -pdy * r, ay = pdx * r;
                    if (cr > 0) { arista(x0, y0, x0 - ax, y0 - ay); arista(x0 - ax, y0 - ay, x0 - nx, y0 - ny); arista(x0 - nx, y0 - ny, x0, y0); }
                    else        { arista(x0, y0, x0 + nx, y0 + ny); arista(x0 + nx, y0 + ny, x0 + ax, y0 + ay); arista(x0 + ax, y0 + ay, x0, y0); }
                }
            }
            pdx = dx; pdy = dy; hay = true;
        }
        if (!cerrado) redondel(s_x[a + n - 1], s_y[a + n - 1], r);
    }
    vuelca(&p);
}

void lz_fondo(rgb_t c)
{
    uint16_t v = a565(c);
    for (int y = s_ry0; y < s_ry1; y++) { uint16_t *f = s_px + y * LZ_W; for (int x = s_rx0; x < s_rx1; x++) f[x] = v; }
}

/* ---- Letras ---- */
static uint32_t siguiente(const char **p)
{
    const uint8_t *s = (const uint8_t *)*p; uint32_t c = s[0];
    if (c == 0) return 0;
    if (c < 0x80) { *p += 1; return c; }
    if ((c & 0xE0) == 0xC0 && s[1]) { *p += 2; return ((c & 31U) << 6) | (s[1] & 63U); }
    if ((c & 0xF0) == 0xE0 && s[1] && s[2]) { *p += 3; return ((c & 15U) << 12) | ((s[1] & 63U) << 6) | (s[2] & 63U); }
    *p += 1; return '?';
}
static const letra_t *busca(uint32_t c)
{
    for (int i = 0; i < LETRAS_N; i++) if (LETRAS[i].cod == c) return &LETRAS[i];
    return NULL;
}
float lz_texto_ancho(const char *t, float tam)
{
    float w = 0; uint32_t c;
    while ((c = siguiente(&t)) != 0) { const letra_t *l = busca(c); if (l) w += (float)l->avance; }
    return w * tam / 1000.0f;
}
float lz_texto_cabe(const char *t, float tam, float max)
{
    float w = lz_texto_ancho(t, tam); return w > max ? tam * max / w : tam;
}
void lz_texto(const char *t, float x, float y, float tam, int alin, rgb_t c, float alfa, float baile)
{
    float e = tam / 1000.0f; uint32_t u; int i = 0;
    if (alin >= 0) { float w = lz_texto_ancho(t, tam); x -= alin == 0 ? w * 0.5f : w; }
    while ((u = siguiente(&t)) != 0) {
        const letra_t *l = busca(u); if (!l) continue;
        const float av = (float)l->avance * e;
        lz_guarda();
        lz_mueve(x + av * 0.5f, y);
        if (baile > 0) { lz_mueve(0, sinf((float)i * 2.4f + (float)u) * baile * tam * 0.035f); lz_gira(sinf((float)i * 1.9f + (float)u * 0.7f) * baile * 0.06f); }
        lz_escala(e, -e); lz_mueve(-(float)l->avance * 0.5f, 0);
        lz_empieza();
        const int16_t *d = &LETRAS_TRAZOS[l->ini], *f = d + l->largo;
        while (d < f) {
            if (d[0] == 0) { lz_a(d[1], d[2]); d += 3; }
            else if (d[0] == 1) { lz_l(d[1], d[2]); d += 3; }
            else { lz_q(d[1], d[2], d[3], d[4]); d += 5; }
        }
        lz_rellena(c, alfa);
        lz_recupera();
        x += av; i++;
    }
}
