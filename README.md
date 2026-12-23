# Copas

Contador de cervezas, cubatas y vinos para el Kode Dot. Eliges un tope, cada copa enciende una bombilla de la guirnalda y, si te pasas, saltan los plomos.

Solo cuenta copas. No sabe cuánto alcohol llevas ni si puedes conducir.

## Cómo se usa

1. Elige cuántas copas quieres como máximo con **−** y **+**, y toca **Empezar**.
2. Cada vez que te sirvan, **toca el vaso**.
3. ¿Te has equivocado? **Deshacer**, abajo a la izquierda. Puedes deshacer varias seguidas.
4. ¿Un vaso de agua? **Agua**, abajo a la derecha. No cuenta para el tope.
5. Para cambiar el tope, toca **la etiqueta de arriba**. Ahí está también **Empezar de cero**, que pregunta antes de borrar.

Con los botones, sin mirar mucho:

| Botón | Qué hace |
|---|---|
| Cruceta izquierda | Cerveza |
| Cruceta arriba | Cubata |
| Cruceta derecha | Vino |
| Cruceta abajo | Cambiar el tope |
| Azul | Agua |
| Rojo, un toque | Deshacer |
| Rojo, 3 segundos | Salir de la app |

- La cuenta se guarda con cada toque. Puedes salir o apagar el Kode y seguirá ahí. Tampoco se borra a medianoche.
- La pantalla se apaga a los 45 segundos. El primer toque solo la enciende, no suma nada.
- Dos toques muy seguidos en el mismo vaso cuentan como uno.
- Pon el Kode en hora antes de empezar. Sin hora, al reiniciarlo deja de decir hace cuánto fue la última.

## Instalarla en el Kode

### Con la tarjeta microSD (lo más fácil)

1. Apaga el Kode, saca su tarjeta microSD (ranura del lado izquierdo, abajo) y métela en el Mac con un lector.
2. Haz doble clic en **`Copiar a la tarjeta.command`**, escribe el número de la tarjeta y pulsa Intro. No borra nada de lo que haya.
3. Expulsa la tarjeta en el Finder y devuélvela al Kode.
4. Enciende el Kode. Pulsa el botón azul, entra en **All** y toca **Copas**. La primera vez tarda unos segundos en instalarse.

### Con el cable USB-C

1. Enciende el Kode y conéctalo a este Mac con un cable **de datos** (los que solo cargan no valen).
2. Haz doble clic en **`Instalar por cable.command`** y responde `s`.
3. Espera a que ponga «Listo». El Kode se reinicia y abre Copas solo.

Por cable sale sin su dibujo en la lista de apps, pero funciona igual.

### Si algo falla

- **«No veo el Kode»:** prueba con otro cable.
- **El Kode se queda colgado:** mantén el rojo y la cruceta izquierda 2 segundos y suelta. La cuenta no se pierde.
- **Quitarla:** en la lista de apps, mantén el dedo sobre Copas y toca **Remove**.

No uses nunca `idf.py erase-flash`: borra el sistema del Kode.

## Qué hay en la carpeta

- `copas.bin`: la app 1.0.0, lista para instalar.
- `capturas/`: cómo se ve cada pantalla.
- `app/`: el código de la app.
- `util/` y `sim/`: utilidades y pruebas. Las del emulador necesitan [kode-emu](https://github.com/kodediy/kode-emu), que no está incluido.

## Compilarla

Con [ESP-IDF 6.1](https://docs.espressif.com/projects/esp-idf/en/v6.1/esp32p4/get-started/) activado en la terminal:

```bash
cd app && idf.py build
```

El SDK de Kode se descarga solo la primera vez. Sale en `app/build/copas.bin`.

## Licencia

El código es GPL-3.0-or-later, como el [SDK de Kode](https://github.com/kodediy/kode-sdk) que usa: ver [LICENSE](LICENSE) y [app/NOTICE.md](app/NOTICE.md), con el permiso adicional para RFAL, que se aplica también a este código.

La letra es Outfit, con licencia [OFL 1.1](licencias/Outfit-OFL.txt).

App no oficial: no está hecha ni avalada por Kode.
