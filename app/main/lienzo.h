/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Motor de dibujo vectorial con bordes suaves, sobre RGB565.
 * C puro: no sabe nada del Kode Dot (sirve igual en el Mac o en una web). */
#ifndef LIENZO_H_
#define LIENZO_H_
#include <stdbool.h>
#include <stdint.h>

#define LZ_W 410
#define LZ_H 502

typedef uint32_t rgb_t; /* 0xRRGGBB */

void  lz_init(void);
void  lz_destino(uint16_t *px);                 /* 410 x 502 */
void  lz_recorte(int x0, int y0, int x1, int y1);
rgb_t lz_mezcla(rgb_t a, rgb_t b, float t);

/* Transformación (se apila) */
void  lz_guarda(void);
void  lz_recupera(void);
void  lz_mueve(float x, float y);
void  lz_gira(float rad);
void  lz_escala(float x, float y);
void  lz_identidad(void);
void  lz_punto(float x, float y, float *ox, float *oy);

/* Trazado */
void  lz_empieza(void);
void  lz_a(float x, float y);                                  /* mover   */
void  lz_l(float x, float y);                                  /* línea   */
void  lz_q(float cx, float cy, float x, float y);              /* cuadrática */
void  lz_c(float ax, float ay, float bx, float by, float x, float y);
void  lz_elipse(float cx, float cy, float rx, float ry);
void  lz_caja(float x, float y, float w, float h, float r);
void  lz_mancha(const float *xy, int n);                       /* curva cerrada por n puntos */
void  lz_curva(const float *xy, int n);                        /* curva abierta por n puntos */

/* Pintar el trazado */
void  lz_rellena(rgb_t c, float alfa);
void  lz_trazo(float ancho, rgb_t c, float alfa, bool cerrado);
/* Grano de imprenta: puntos cuya densidad va de v0 (en x0,y0) a v1 (en x1,y1) */
void  lz_grano(rgb_t c, float x0, float y0, float v0, float x1, float y1, float v1);
/* Lo mismo en redondo: v0 en el centro, v1 a distancia r */
void  lz_grano_radial(rgb_t c, float cx, float cy, float r, float v0, float v1);

void  lz_fondo(rgb_t c);

/* Letras: tam es la altura de la eme en píxeles. alin: -1 izquierda, 0 centro, 1 derecha.
 * baile: cuánto se tuercen las letras, como recortadas a mano. */
float lz_texto_ancho(const char *utf8, float tam);
void  lz_texto(const char *utf8, float x, float y, float tam, int alin, rgb_t c, float alfa, float baile);
float lz_texto_cabe(const char *utf8, float tam, float ancho_max); /* tamaño que cabe */
#endif
