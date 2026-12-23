#include "../app/main/copas.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    copas_t c, d; char t[COPAS_TXT_MAX]; int tp; int64_t h; const int64_t T = 1798110000;
    copas_vacia(&c, 4); c.empezada = true;
    assert(copas_deshace(&c) == -1 && !copas_ultima(&c, &tp, &h));
    copas_suma(&c, CERVEZA, T); copas_suma(&c, CUBATA, T + 600); copas_suma(&c, VINO, T + 1200); copas_suma(&c, AGUA, T + 1300);
    assert(copas_total(&c) == 3 && copas_cuenta(&c, AGUA) == 1 && copas_desde_agua(&c) == 0);
    assert(copas_ultima(&c, &tp, &h) && tp == VINO && h == T + 1200);
    copas_escribe(&c, true, t); assert(copas_lee(&d, t)); puts(t);
    assert(d.tope == 4 && d.empezada && copas_total(&d) == 3 && copas_cuenta(&d, AGUA) == 1);
    assert(copas_ultima(&d, &tp, &h) && tp == VINO && h == T + 1200);
    assert(copas_deshace(&d) == AGUA && copas_deshace(&d) == VINO && copas_total(&d) == 2);
    copas_escribe(&c, false, t); assert(copas_lee(&d, t) && copas_ultima(&d, &tp, &h) && h == SIN_HORA);
    /* muchas: no se pierde ninguna y siempre cabe */
    copas_vacia(&c, 12);
    for (int i = 0; i < 300; i++) { copas_suma(&c, i % 4, T + i * 3600); copas_escribe(&c, true, t);
        assert(strlen(t) < COPAS_TXT_MAX && copas_lee(&d, t));
        for (int k = 0; k < 4; k++) assert(copas_cuenta(&d, k) == copas_cuenta(&c, k)); }
    assert(copas_total(&c) == 225); printf("%zu bytes\n", strlen(t));
    /* basura: no la acepta ni toca lo que había */
    const char *malas[] = { "", "hola", "2 4 1 1 0 0 0 0 0 ", "1 99 1 1 0 0 0 0 0 ", "1 4 1 1 0 0 0 0 0 c0", "1 4 1 1 0 0 0 0 0 x000" };
    for (int i = 0; i < 6; i++) assert(!copas_lee(&d, malas[i]));
    assert(!copas_lee(&d, NULL) && copas_cuenta(&d, AGUA) == 75);
    puts("pruebas de la cuenta: bien");
    return 0;
}
