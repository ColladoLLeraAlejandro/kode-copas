/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copas, para el Kode Dot. Aquí solo está lo propio del aparato: pantalla, toque, botones,
 * vibración, luz y guardado. Lo demás vive en escena.c, copas.c y lienzo.c. */
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_pm.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "kode.h"
#include "escena.h"
#include "lienzo.h"

KODE_APP_MANIFEST("Copas", "tools");

#define CLAVE        "cuenta"
#define AVISA_MS     20000U  /* sin tocar nada: se oscurece y avisa de que se duerme */
#define DUERME_MS    30000U  /* y a esto, reposo */
#define VISTA_MS     6000U   /* despierta con un azul: se ve la cuenta, pero no se apunta */
/* Lo que esta app no usa nunca: ni sonido, ni tarjeta, ni radio. */
#define SOBRA (KODE_REST_SOUND | KODE_REST_CARD | KODE_REST_RADIO)

static QueueHandle_t s_toques, s_avisos;
typedef struct { int8_t boton; int16_t x, y; } toque_t;   /* boton -1: un dedo; REPOSO: azul mantenido; ROJO_BAJA: quizá se va a KodeOS */
#define REPOSO 100
#define ROJO_BAJA 101
#define AZUL_BAJA 102

static void entra(int b, int16_t x, int16_t y) { toque_t t = { (int8_t)b, x, y }; (void)xQueueSend(s_toques, &t, 0); }
static void al_tocar(const kode_event_t *e) { entra(-1, e->x, e->y); }
static void pad_izq(const kode_event_t *e) { (void)e; entra(B_IZQUIERDA, 0, 0); }
static void pad_arr(const kode_event_t *e) { (void)e; entra(B_ARRIBA, 0, 0); }
static void pad_der(const kode_event_t *e) { (void)e; entra(B_DERECHA, 0, 0); }
static void pad_aba(const kode_event_t *e) { (void)e; entra(B_ABAJO, 0, 0); }

/* El rojo y el azul cuentan al soltarlos, y solo si fue corto. Rojo mantenido es salir a KodeOS,
 * y salir no debe quitar una copa; azul mantenido es dormir. El sistema avisa a los 600 ms. */
static atomic_bool s_rojo_largo, s_azul_largo;
static void rojo_baja(const kode_event_t *e) { (void)e; atomic_store(&s_rojo_largo, false); entra(ROJO_BAJA, 0, 0); }
static void rojo_largo(const kode_event_t *e) { (void)e; atomic_store(&s_rojo_largo, true); }
static void rojo_sube(const kode_event_t *e) { (void)e; if (!atomic_load(&s_rojo_largo)) entra(B_ROJO, 0, 0); }
static void azul_baja(const kode_event_t *e) { (void)e; atomic_store(&s_azul_largo, false); entra(AZUL_BAJA, 0, 0); }
static void azul_largo(const kode_event_t *e) { (void)e; atomic_store(&s_azul_largo, true); entra(REPOSO, 0, 0); }
static void azul_sube(const kode_event_t *e) { (void)e; if (!atomic_load(&s_azul_largo)) entra(B_AZUL, 0, 0); }

/* Vibrar y encender la luz esperan al motor: van aparte para no frenar el dibujo. */
static void tarea_avisos(void *nada)
{
    static const char *const V[] = { NULL, "click", "tick", "double", "warning", "error" };
    salida_t s; (void)nada;
    for (;;) {
        if (xQueueReceive(s_avisos, &s, portMAX_DELAY) != pdTRUE) continue;
        if (s.led_cambia) { if (s.r | s.g | s.b) (void)kode_led_set_rgb(s.r, s.g, s.b); else (void)kode_led_off(); }
        if (s.vibra != V_NADA && !kode_haptic_play(V[s.vibra])) kode_print("vibración: %s", kode_error());
    }
}

/* Segundos del reloj; si el Kode no tiene hora puesta, los que lleva encendido. */
static int64_t ahora(bool *real)
{
    int64_t t = kode_time_unix();
    *real = t > 1700000000;
    return *real ? t : (int64_t)(kode_uptime_ms() / 1000U);
}

static bool guarda(bool real)
{
    char txt[COPAS_TXT_MAX];
    copas_escribe(app_cuenta(), real, txt);
    const bool ok = kode_setting_set(CLAVE, txt);
    kode_print("%s: %s", ok ? "guardado" : "NO GUARDADO", ok ? txt : kode_error());
    return ok;
}

/* ---------------- Reposo ---------------- */
typedef enum { ACTIVA, VISTA } modo_t;

static bool pide(uint32_t partes, const char *que)
{
    const uint32_t t = kode_uptime_ms();
    const bool ok = kode_rest(partes, NULL);
    kode_print("reposo de %s: %s, %u ms", que, ok ? "bien" : kode_error(), (unsigned)(kode_uptime_ms() - t));
    return ok;
}

/* Red de seguridad. Antes de cada siesta del procesador se apunta la hora y al despertar se borra.
 * Si al abrir la app sigue apuntada y es reciente, es que se colgó durmiendo: desde entonces solo
 * se apaga la pantalla, que gasta más pero no falla. Si es vieja, fue el Kode, que se apagó solo.
 * Guardado: "fallos hora"; hora 0 es despierta, 1 es sin reloj. */
#define CLAVE_SIESTA "siesta"
#define FALLOS_MAX   2
static int s_fallos;
static void siesta_apunta(int64_t hora)
{
    char b[32]; snprintf(b, sizeof b, "%d %lld", s_fallos, (long long)hora);
    if (!kode_setting_set(CLAVE_SIESTA, b)) kode_print("siesta: %s", kode_error());
}
/* Devuelve true si la app viene de un cuelgue dormida: puede estar en un bolsillo. */
static bool siesta_revisa(void)
{
    long long hora = 0; bool real; const int64_t t = ahora(&real);
    if (sscanf(kode_setting_get(CLAVE_SIESTA), "%d %lld", &s_fallos, &hora) != 2 || hora == 0) return false;
    if (hora == 1 || !real) s_fallos++;                       /* sin reloj no se sabe: hacen falta dos */
    else if (t - hora < 19 * 60) s_fallos = FALLOS_MAX;
    else { siesta_apunta(0); return false; }
    kode_print("la última siesta no acabó: %d fallos, %s", s_fallos, s_fallos >= FALLOS_MAX ? "ya no duermo el procesador" : "sigo");
    siesta_apunta(0); return true;
}

/* Cuenta las siestas de verdad. El sistema puede despertar al procesador sin avisar a la app (un botón
 * rozado, una tarea suya): si pasa un minuto sin siestas, hay que volver a pedirla. */
static volatile uint32_t s_siestas;
static IRAM_ATTR esp_err_t siesta_cuenta(int64_t us, void *nada) { (void)us; (void)nada; s_siestas = s_siestas + 1U; return ESP_OK; }

/* Apaga la pantalla y el táctil y deja dormir al procesador. No vuelve hasta que se aprieta el azul: los
 * demás botones despiertan un instante al procesador, pero ni encienden la pantalla ni apuntan. */
static void duerme(void)
{
    toque_t q; bool cpu = false, dentro = true;
    (void)kode_led_off(); (void)xQueueReset(s_toques);
    if (!pide(KODE_REST_SCREEN | KODE_REST_TOUCH, "pantalla")) (void)kode_display_sleep(true);
    /* Mandar la radio a reposo puede tardar segundos: antes, un respiro por si se arrepiente. */
    if (xQueueReceive(s_toques, &q, pdMS_TO_TICKS(4000U)) == pdTRUE && q.boton == AZUL_BAJA) return;
    (void)pide(SOBRA, "radio y sonido");
    while (dentro) {
        /* Con el cable puesto el sistema no deja dormir al procesador: se vuelve a pedir al quitarlo. */
        if (!cpu && s_fallos < FALLOS_MAX && !kode_power_is_usb_connected()) {
            bool real; const int64_t h = ahora(&real);
            siesta_apunta(real ? h : 1); cpu = pide(KODE_REST_CPU, "procesador");
            if (!cpu) siesta_apunta(0);
        }
        const uint32_t antes = s_siestas;
        if (xQueueReceive(s_toques, &q, pdMS_TO_TICKS(cpu ? 60000U : 10000U)) == pdTRUE) {
            if (q.boton == AZUL_BAJA) dentro = false;
            if (cpu && (!dentro || q.boton == ROJO_BAJA)) siesta_apunta(0);
            cpu = false;
            if (q.boton == ROJO_BAJA) kode_delay(4000);       /* deja acabar la salida a KodeOS */
        } else if (s_siestas - antes < 2U || kode_power_is_usb_connected()) cpu = false;
    }
}

void app_main(void)
{
    kode_init();
    uint16_t *const px = heap_caps_malloc(LZ_W * LZ_H * 2, MALLOC_CAP_SPIRAM);
    uint16_t *const fondo = heap_caps_malloc(LZ_W * LZ_H * 2, MALLOC_CAP_SPIRAM);
    s_toques = xQueueCreate(8, sizeof(toque_t)); s_avisos = xQueueCreate(12, sizeof(salida_t));
    if (!px || !fondo || !s_toques || !s_avisos) { kode_print("sin memoria"); return; }
    (void)xTaskCreate(tarea_avisos, "avisos", 6144, NULL, 3, NULL);

    const char *const antes = kode_setting_get(CLAVE);
    kode_print("al abrir: \"%s\"", antes);
    app_inicia(fondo, antes);
    const bool de_cuelgue = siesta_revisa();
    esp_pm_sleep_cbs_register_config_t cuenta = { .exit_cb = siesta_cuenta };
    if (esp_pm_light_sleep_register_cbs(&cuenta) != ESP_OK) kode_print("siestas: sin contador");

    (void)kode_screen_new(NULL);
    const kode_canvas_t lienzo = kode_screen_add_canvas(KODE_CANVAS_WIDTH_MAX, KODE_CANVAS_HEIGHT_MAX);
    if (!lienzo) kode_print("pantalla: %s", kode_error());
    int16_t tx, ty; (void)kode_touch_read(&tx, &ty);          /* enciende el táctil */
    static const struct { const char *ev; kode_listener_t fn; } OYE[] = {
        { KODE_EVENT_BUTTON_LEFT_PRESSED, pad_izq }, { KODE_EVENT_BUTTON_UP_PRESSED, pad_arr },
        { KODE_EVENT_BUTTON_RIGHT_PRESSED, pad_der }, { KODE_EVENT_BUTTON_DOWN_PRESSED, pad_aba },
        { KODE_EVENT_BUTTON_BOTTOM_PRESSED, rojo_baja }, { KODE_EVENT_BUTTON_BOTTOM_HELD, rojo_largo }, { KODE_EVENT_BUTTON_BOTTOM_RELEASED, rojo_sube },
        { KODE_EVENT_BUTTON_TOP_PRESSED, azul_baja }, { KODE_EVENT_BUTTON_TOP_HELD, azul_largo }, { KODE_EVENT_BUTTON_TOP_RELEASED, azul_sube } };
    for (unsigned i = 0; i < sizeof OYE / sizeof OYE[0]; i++) if (!kode_event_add_listener(OYE[i].ev, OYE[i].fn)) kode_print("%s: %s", OYE[i].ev, kode_error());
    if (!kode_event_add_listener(KODE_EVENT_TOUCH_PRESSED, al_tocar)) kode_print("táctil: %s", kode_error());

    uint32_t t_ant = kode_uptime_ms(), t_uso = t_ant, t_reint = 0, t_med = t_ant, cuadros = 0, ms_dib = 0, ms_env = 0;
    bool pendiente = false, vivo = true, avisado = false, a_dormir = false;
    bool traga = false;                                       /* el azul que despierta no cuenta también al soltarlo */
    modo_t modo = de_cuelgue ? VISTA : ACTIVA; toque_t q; bool hay = false;
    if (de_cuelgue) app_fila(F_VISTA);                        /* no apunta hasta que se pulse el azul */

    for (;;) {
        uint32_t t = kode_uptime_ms();
        bool real; const int64_t h = ahora(&real);

        for (; hay || xQueueReceive(s_toques, &q, 0) == pdTRUE; hay = false) {
            if (traga && (q.boton == B_AZUL || q.boton == REPOSO)) { traga = false; continue; }
            if (q.boton == AZUL_BAJA) traga = modo == VISTA;
            if (modo == VISTA) {
                if (q.boton == AZUL_BAJA) { modo = ACTIVA; app_fila(F_NORMAL); (void)kode_rest_end(); t_uso = t; kode_print("despierta"); }
                else if (q.boton == B_ROJO || q.boton == REPOSO) a_dormir = true;
                continue;                                     /* a medio despertar no se apunta nada */
            }
            t_uso = t;
            if (q.boton == ROJO_BAJA || q.boton == AZUL_BAJA) continue;
            if (q.boton == REPOSO) a_dormir = true;
            else if (avisado && (q.boton == B_AZUL || (q.boton < 0 && q.y >= 436))) { }   /* tapado por el aviso: solo despeja */
            else if (q.boton < 0) app_toque(q.x, q.y, h);
            else app_boton((boton_t)q.boton, h);
        }
        const uint32_t quieta = t - t_uso;
        if (quieta > (modo == VISTA ? VISTA_MS : DUERME_MS)) a_dormir = true;
        if (modo == ACTIVA && avisado != (quieta > AVISA_MS)) {
            avisado = !avisado; app_fila(avisado ? F_SUENO : F_NORMAL);
        }

        const salida_t s = app_salida();
        if (s.guardar || (pendiente && t - t_reint > 1000U)) {
            const bool ya = pendiente;
            pendiente = !guarda(real); t_reint = t;
            if (pendiente && !ya) app_avisa("No puedo guardar");
        }
        if (s.led_cambia || s.vibra != V_NADA) (void)xQueueSend(s_avisos, &s, 0);

        if (a_dormir) {
            a_dormir = false;
            if (pendiente) pendiente = !guarda(real);
            kode_print("a dormir"); duerme();
            /* Primero el dibujo al día y luego la luz, para no enseñar el cuadro viejo. */
            bool r2; const int64_t h2 = ahora(&r2);
            modo = VISTA; traga = true; avisado = false; app_fila(F_VISTA);
            (void)app_cuadro(px, 0.1f, h2); (void)kode_draw_pixels(lienzo, 0, 0, LZ_W, LZ_H, px, LZ_W);
            (void)kode_display_sleep(false);
            t_ant = t_uso = kode_uptime_ms(); kode_print("a la vista"); continue;
        }

        vivo = app_cuadro(px, (float)(t - t_ant) / 1000.0f, h); t_ant = t;
        /* En una pantalla AMOLED, dibujar oscuro ya gasta menos, y así se respeta el brillo que él tenga. */
        if (avisado) for (int i = 0; i < LZ_W * 436; i++) px[i] = (px[i] >> 2) & 0x39E7;
        const uint32_t t_env = kode_uptime_ms(); ms_dib += t_env - t;
        (void)kode_draw_pixels(lienzo, 0, 0, LZ_W, LZ_H, px, LZ_W);
        ms_env += kode_uptime_ms() - t_env; cuadros++;
        if (t - t_med > 10000U) {
            kode_print("%u cuadros/s; por cuadro, %u ms de dibujo y %u de envío", (unsigned)(cuadros * 1000U / (t - t_med)), (unsigned)(ms_dib / cuadros), (unsigned)(ms_env / cuadros));
            t_med = t; cuadros = 0; ms_dib = 0; ms_env = 0;
        }
        /* 30 cuadros por segundo con animación, 10 en calma y 2 cuando ya nadie mira. Un toque no espera. */
        const uint32_t gasto = kode_uptime_ms() - t, meta = avisado ? 500U : (vivo ? 33U : 100U);
        kode_delay(4);
        hay = xQueueReceive(s_toques, &q, pdMS_TO_TICKS(gasto + 4U < meta ? meta - gasto - 4U : 0U)) == pdTRUE;
    }
}
