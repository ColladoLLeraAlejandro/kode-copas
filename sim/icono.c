/* El icono: la jarra bajo una bombilla encendida. */
#include "../app/main/escena.c"
#include <stdlib.h>
static uint16_t P[LZ_W * LZ_H];
int main(void)
{
    lz_init(); lz_destino(P); lz_fondo(0x153F3E); s_pal = PAL[0]; s_t = 0.8f;
    lz_empieza(); lz_caja(0, 0, 400, 400, 0); lz_grano_radial(0x24605A, 200, 180, 230, 0.6f, 0);
    lz_empieza(); lz_a(-5, 40); lz_q(200, 110, 405, 40); lz_trazo(9, TINTA, 1, false);
    bombilla(200, 74, 22, 1, VINO_L, 0, 0); bombilla(78, 62, 18, 1, LIMA, 0.1f, 0); bombilla(322, 62, 18, 1, MOSTAZA, -0.1f, 0);
    vaso_t v = { .nivel = 1, .ola = 2, .serv = 9, .linea = CREMA, .cara = { .abre = 1, .my = -0.3f, .sonrisa = 1.2f, .rubor = 0.5f, .parpado = MOSTAZA } };
    lz_guarda(); lz_mueve(200, 372); lz_escala(1.6f, 1.6f); jarra(&v); lz_recupera();
    printf("P6 400 400 255\n"); for (int y = 0; y < 400; y++) for (int x = 0; x < 400; x++) { uint16_t c = P[y * LZ_W + x]; putchar((c >> 11) * 255 / 31); putchar(((c >> 5) & 63) * 255 / 63); putchar((c & 31) * 255 / 31); }
    return 0;
}
