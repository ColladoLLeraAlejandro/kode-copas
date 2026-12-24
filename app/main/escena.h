/* SPDX-License-Identifier: GPL-3.0-or-later */
/* La app entera menos el aparato: recibe toques, botones y tiempo; devuelve el dibujo y
 * lo que hay que guardar, vibrar o alumbrar. C puro: vale para el Kode, el Mac o una web. */
#ifndef ESCENA_H_
#define ESCENA_H_
#include "copas.h"

typedef enum { B_IZQUIERDA, B_ARRIBA, B_DERECHA, B_ABAJO, B_AZUL, B_ROJO } boton_t;
typedef enum { V_NADA, V_TOQUE, V_SUAVE, V_AVISO, V_TOPE, V_PASADO } vibra_t;

typedef struct {
    bool    guardar;   /* la cuenta ha cambiado: hay que escribirla ya */
    vibra_t vibra;
    bool    led_cambia;
    uint8_t r, g, b;
} salida_t;

/* fondo: memoria para 410 x 502 píxeles, que se queda la app. */
void app_inicia(uint16_t *fondo, const char *guardado);
void app_toque(int x, int y, int64_t ahora);
void app_boton(boton_t b, int64_t ahora);
/* Fila de abajo: normal; aviso de que se va a dormir; o cuenta a la vista pero sin poder apuntar. */
typedef enum { F_NORMAL, F_SUENO, F_VISTA } fila_t;
void app_fila(fila_t f);
/* Avanza dt segundos y dibuja en px. Devuelve true si hay animación viva. */
bool app_cuadro(uint16_t *px, float dt, int64_t ahora);
salida_t app_salida(void);        /* lo pendiente desde la última vez */
const copas_t *app_cuenta(void);
void app_avisa(const char *m);     /* un aviso del aparato, p. ej. que no pudo guardar */
#endif
