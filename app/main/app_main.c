/* Copas, para el Kode Dot. Aquí solo está lo propio del aparato: pantalla, toque, botones,
 * vibración, luz y guardado. Lo demás vive en escena.c, copas.c y lienzo.c. */
#include <stdatomic.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "kode.h"
#include "escena.h"
#include "lienzo.h"

KODE_APP_MANIFEST("Copas", "tools");

#define CLAVE        "cuenta"
#define DUERME_MS    45000U  /* sin tocar nada, la pantalla se apaga para no gastar batería */

static QueueHandle_t s_toques, s_avisos;
typedef struct { int16_t x, y; } toque_t;

static void al_tocar(const kode_event_t *e)
{
    toque_t t = { e->x, e->y };
    (void)xQueueSend(s_toques, &t, 0);
}

/* El rojo deshace al soltarlo, y solo si fue corto: mantenido es salir a KodeOS, y salir no
 * debe quitar una copa. El sistema avisa a los 600 ms de tenerlo apretado. */
static atomic_bool s_rojo_largo, s_rojo_corto;
static void rojo_baja(const kode_event_t *e) { (void)e; atomic_store(&s_rojo_largo, false); }
static void rojo_largo(const kode_event_t *e) { (void)e; atomic_store(&s_rojo_largo, true); }
static void rojo_sube(const kode_event_t *e) { (void)e; if (!atomic_load(&s_rojo_largo)) atomic_store(&s_rojo_corto, true); }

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

    (void)kode_screen_new(NULL);
    const kode_canvas_t lienzo = kode_screen_add_canvas(KODE_CANVAS_WIDTH_MAX, KODE_CANVAS_HEIGHT_MAX);
    if (!lienzo) kode_print("pantalla: %s", kode_error());
    int16_t tx, ty; (void)kode_touch_read(&tx, &ty);          /* enciende el táctil */
    if (!kode_event_add_listener(KODE_EVENT_TOUCH_PRESSED, al_tocar)) kode_print("táctil: %s", kode_error());
    if (!kode_event_add_listener(KODE_EVENT_BUTTON_BOTTOM_PRESSED, rojo_baja)
        || !kode_event_add_listener(KODE_EVENT_BUTTON_BOTTOM_HELD, rojo_largo)
        || !kode_event_add_listener(KODE_EVENT_BUTTON_BOTTOM_RELEASED, rojo_sube)) kode_print("rojo: %s", kode_error());

    static const char *const NOMBRE[] = { KODE_BUTTON_LEFT, KODE_BUTTON_UP, KODE_BUTTON_RIGHT, KODE_BUTTON_DOWN, KODE_BUTTON_TOP };
    static const boton_t BOTON[] = { B_IZQUIERDA, B_ARRIBA, B_DERECHA, B_ABAJO, B_AZUL };
    uint32_t t_ant = kode_uptime_ms(), t_uso = t_ant, t_reint = 0, t_med = t_ant, cuadros = 0, ms_dib = 0;
    bool dormida = false, pendiente = false, vivo = true;

    for (;;) {
        const uint32_t t = kode_uptime_ms();
        bool real; const int64_t h = ahora(&real);
        bool uso = false; toque_t q;

        while (xQueueReceive(s_toques, &q, 0) == pdTRUE) { if (!dormida && !uso) app_toque(q.x, q.y, h); uso = true; }
        for (int i = 0; i < 5; i++) if (kode_button_was_pressed(NOMBRE[i])) { if (!dormida) app_boton(BOTON[i], h); uso = true; }
        if (atomic_exchange(&s_rojo_corto, false)) { if (!dormida) app_boton(B_ROJO, h); uso = true; }

        if (uso) {
            t_uso = t;
            if (dormida) { dormida = false; (void)kode_display_sleep(false); t_ant = kode_uptime_ms(); continue; }
        } else if (!dormida && t - t_uso > DUERME_MS) {
            dormida = kode_display_sleep(true);
            if (!dormida) t_uso = t;
        }

        const salida_t s = app_salida();
        if (s.guardar || (pendiente && t - t_reint > 1000U)) {
            const bool ya = pendiente;
            pendiente = !guarda(real); t_reint = t;
            if (pendiente && !ya) app_avisa("No puedo guardar");
        }
        if (s.led_cambia || s.vibra != V_NADA) (void)xQueueSend(s_avisos, &s, 0);

        if (dormida) { kode_delay(40); t_ant = kode_uptime_ms(); continue; }

        vivo = app_cuadro(px, (float)(t - t_ant) / 1000.0f, h); t_ant = t;
        (void)kode_draw_pixels(lienzo, 0, 0, LZ_W, LZ_H, px, LZ_W);
        ms_dib += kode_uptime_ms() - t; cuadros++;
        if (t - t_med > 10000U) {
            kode_print("%u cuadros/s, %u ms por dibujo", (unsigned)(cuadros * 1000U / (t - t_med)), (unsigned)(ms_dib / cuadros));
            t_med = t; cuadros = 0; ms_dib = 0;
        }
        /* 30 cuadros por segundo con animación, 15 en reposo; siempre un respiro para el sistema. */
        const uint32_t gasto = kode_uptime_ms() - t, meta = vivo ? 33U : 66U;
        kode_delay(gasto + 4U < meta ? meta - gasto : 4U);
    }
}
