# Parche 1241: cinco Mac más: 128K, 512K, II, IIx y SE/30

<!-- SOMA_1241_MAC_MAS -->

Va encima del 1240. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

SOMA MAC pasa de cuatro ordenadores a nueve. Los nuevos:

| Mac | Procesador | Pantalla | ROM |
|---|---|---|---|
| Macintosh 128K (1984) | 68000 | 512 x 342, blanco y negro | 64 KB, `28BA61CE` o `28BA4E50` |
| Macintosh 512K (1984) | 68000 | 512 x 342, blanco y negro | la misma |
| Macintosh II (1987) | 68020 y 68881, sin MMU | color, tarjeta propia | 256 KB, `97851DB6` o `9779D2C4`; también `97221136` |
| Macintosh IIx (1988) | 68030 y 68882 | color, tarjeta propia | 256 KB, `97221136` |
| Macintosh SE/30 (1989) | 68030 y 68882 | 512 x 342, blanco y negro | la misma del IIx y el IIcx |

Con un solo archivo, el de `97221136`, se encienden el IIcx, el IIx, el SE/30 y el II.

## Cómo

- **Una ROM, varios ordenadores.** `mac_rom_que` devuelve un bit por cada modelo. La ROM de verdad averigua en cuál está leyendo dos patillas (PA6 del primer VIA y PB3
  del segundo), así que cada perfil lleva las suyas: II 0/1, IIx 0/0, SE/30 1/0, IIcx 1/1 («Macintosh Technical Notes»).
- **El Macintosh II no tiene MMU.** Un chip de la placa convierte las direcciones de 24 bits; se elige con PB3 del segundo VIA (`amu()` en `mac_ii.c`). Las instrucciones de la
  MMU dan la excepción de línea F, que es como la ROM sabe que no la hay.
- **La pantalla del SE/30 es una tarjeta más**, en la ranura E, con un solo modo de 512 x 342 y un bit por punto. No se elige monitor ni se apaga solo: tiene interruptor.
- **El 128K y el 512K van solo con disquetes.** Su ROM es de antes de los discos duros y de las carpetas (HFS): la ventana no deja ponerles un disco duro ni la carpeta
  compartida, y avisa si el disquete es de más de 400 KB.
- **La ventana**: los ordenadores van en filas, por fecha. Si no caben, se pasa con la rueda o con las dos flechas. Los números de la configuración no cambian: cada uno
  sigue con sus discos.
- **Cinco fichas nuevas**, con su sistema recomendado; las fechas, los precios y los límites, contrastados con Wikipedia.
- Cada familia recuerda sus ajustes (la memoria del reloj) en su archivo: `somamac.pram`, `somamac2.pram` (los de ranuras), `somamac3.pram` (SE/30) y `somamac4.pram`
  (128K y 512K).

## Lo que no se ha podido ver

Aquí no hay ROM de Apple: se ha probado con las dos propias, que hacen lo mismo que las de verdad con cada aparato. Arrancar un sistema en estos cinco lo prueba el autor.
Si alguno no llega, `abrir somamac informe` deja `informe.txt`.

## Cómo se prueba

- `test_mac_1222`: el 128K y el 512K. `test_mac_ii_1226`: los cuatro de 256 KB, con su identificación, su ranura, los 24 bits, los discos y la pantalla.
- `test_mac_app_1224`: la ventana con nueve, las filas que no caben, y lo que el 512K no admite. `test_fichas_1227`: las 25 fichas.
- En QEMU: `prueba_somamac_color_1226.py`, con el IIcx, el Plus, el SE/30 y el 512K seguidos.

## Archivos protegidos

No toca ninguno.
