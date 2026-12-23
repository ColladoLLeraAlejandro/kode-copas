/* Dibuja la app en el Mac, sin Kode: un guion de toques y capturas. Uso: copas_sim carpeta */
#include "../app/main/escena.h"
#include "../app/main/lienzo.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static uint16_t F[LZ_W * LZ_H], P[LZ_W * LZ_H]; static int64_t A = 1798110000; static const char *D;
static void anda(float s) { static float r; for (float t = 0; t < s; t += 1.0f / 30) { app_cuadro(P, 1.0f / 30, A); app_salida(); r += 1.0f / 30; if (r >= 1) { r -= 1; A++; } } }
static void foto(const char *n)
{
    char b[300]; snprintf(b, sizeof b, "%s/%s.ppm", D, n); FILE *f = fopen(b, "wb"); fprintf(f, "P6 %d %d 255\n", LZ_W, LZ_H);
    for (int y = 0; y < LZ_H; y++) for (int x = 0; x < LZ_W; x++) { uint16_t c = P[y * LZ_W + x]; float dx = x < 114 ? 114 - x : x > 295 ? x - 295 : 0, dy = y < 114 ? 114 - y : y > 387 ? y - 387 : 0; int v = dx * dx + dy * dy > 114 * 114 && dx > 0 && dy > 0;
        fputc(v ? 90 : (c >> 11) * 255 / 31, f); fputc(v ? 90 : ((c >> 5) & 63) * 255 / 63, f); fputc(v ? 90 : (c & 31) * 255 / 31, f); }
    fclose(f);
}
int main(int n, char **v)
{
    D = n > 1 ? v[1] : "."; app_inicia(F, "");
    anda(1); foto("01-inicio"); app_boton(B_AZUL, A); anda(1); foto("02-vacia");
    app_toque(70, 280, A); anda(0.45f); foto("03-sirve-cerveza"); anda(0.35f); foto("04-chispa"); anda(1.4f); foto("05-una");
    A += 1380; anda(3); app_toque(341, 280, A); anda(0.5f); foto("06-sirve-vino"); anda(2); foto("07-dos-sed"); anda(3); A += 700; anda(1); foto("08-hace");
    app_toque(280, 470, A); anda(0.8f); foto("09-agua"); anda(3);
    app_toque(205, 280, A); anda(0.5f); foto("10-sirve-cubata"); anda(1.7f); foto("11-queda-una"); anda(4);
    app_toque(70, 280, A); anda(2.4f); foto("12-tope"); anda(5); foto("13-tope-luego");
    app_toque(205, 280, A); anda(0.7f); foto("14-plomos"); anda(0.7f); foto("15-negro"); anda(1.8f); foto("16-pasado"); anda(5); foto("17-pasado-luego");
    app_boton(B_ROJO, A); anda(0.5f); foto("18-deshacer"); anda(3); app_boton(B_ABAJO, A); anda(1); foto("19-ajustes"); app_boton(B_ABAJO, A); anda(1); foto("20-borrar");
    clock_t c = clock(); for (int i = 0; i < 300; i++) app_cuadro(P, 0.03f, A); printf("%.2f ms por cuadro en el Mac\n", (double)(clock() - c) / CLOCKS_PER_SEC * 1000 / 300);
    return 0;
}
