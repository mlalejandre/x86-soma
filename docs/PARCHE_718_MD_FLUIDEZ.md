# Parche 718 — Mega Drive fluida con mucho en pantalla

Marcador: `SOMA_718_MD_FLUIDEZ`

Síntoma: el contador marcaba siempre 60, pero los juegos de Mega Drive iban a tirones y se ralentizaban cuando había muchos
objetos en pantalla. Se ha revisado el VDP, el reparto de tiempo entre la 68000, el Z80 y el VDP, y la forma en que los cuadros
llegan a la ventana. Había tres problemas.

## 1. La DMA dejaba a la 68000 sin tiempo (la causa de las ralentizaciones)

Los juegos copian por DMA en cada cuadro la tabla de sprites y las casillas de los personajes que se mueven, casi siempre durante
el borrado vertical. Ahí el VDP copia deprisa: unos 205 bytes por línea en 40 columnas (167 en 32), frente a 18 (16) con la imagen
en marcha. El emulador decidía la velocidad mirando el bit de «borrado vertical» de `v->estado`, pero ese bit no se guarda allí:
solo se calcula al leer el registro de estado. Por eso toda DMA se cobraba como si ocurriera con imagen, unas diez veces más cara
de lo debido. Cuantos más objetos tiene un juego, más copia por DMA, y más tiempo perdía su 68000: el juego no terminaba su cuadro
a tiempo y se ralentizaba, aunque la consola siguiera dando 60 cuadros por segundo.

Ahora el VDP solo apunta cuántas palabras copia, y `md_core.c` calcula cuánto tarda, línea a línea, desde el punto exacto donde
está la 68000. Así, una DMA que empieza al final del borrado y sigue con imagen paga cada parte a su precio. Datos usados:

| Destino     | 32 columnas, imagen | 32 columnas, borrado | 40 columnas, imagen | 40 columnas, borrado |
|-------------|--------------------:|---------------------:|--------------------:|---------------------:|
| VRAM        | 8 palabras/línea    | 83                   | 9                   | 102                  |
| CRAM, VSRAM | 16                  | 167                  | 18                  | 205                  |

Con la imagen apagada (registro 1, bit 6 a cero) se copia siempre a la velocidad del borrado.

Medido con el cartucho de prueba nuevo (80 sprites de 32×32 que se mueven y 2368 palabras de DMA por cuadro): antes, a la 68000 le
quedaba el **16 %** de cada cuadro; ahora le queda el **89 %**, que es lo que tiene una Mega Drive real.

## 2. El VDP, más del doble de rápido

El VDP pintaba cada punto por separado: para cada punto leía la entrada del mapa, hacía dos divisiones y convertía su color. Ahora
hace ese trabajo una vez por casilla, o por línea en el caso de los colores:

- **Planos A y B:** la entrada del mapa y la fila de la casilla se leen una vez y sirven para sus 8 puntos. Si toda la línea
  tiene el mismo desplazamiento vertical, se pinta casilla a casilla. Con desplazamiento por columnas o con el fallo de la ventana
  se sigue punto a punto, pero aprovechando lo ya leído mientras no cambie la casilla.
- **Sprites:** se pintan casilla a casilla, y los que no se ven solo suman sus puntos al límite por línea, como hace el VDP real.
- **Mezcla de capas:** una tabla de 64 entradas dice qué capa se ve en cada punto, y los 64 colores solo se convierten cuando
  cambia la CRAM.

El resultado es el mismo: el VDP nuevo y el anterior se compararon punto a punto, y también en sus indicadores de estado
(desbordamiento y colisión de sprites), en 20 000 líneas con todos los registros, la VRAM, la CRAM y la VSRAM al azar. Salieron
idénticos. El cuadro del cartucho de 80 sprites da la misma huella con los dos, y `test_md_372` sigue dando la imagen de Genesis
Plus GX.

Medido en el anfitrión con `-O2`: el cartucho de 80 sprites pasa de 1,72 a 0,78 ms por cuadro.

## 3. Cuadros sin pintar y medias imágenes

- **Saltos de cuadro:** un cuadro se dejaba sin pintar siempre que el anterior tardaba más de 16,7 ms, medidos en milisegundos
  enteros. Bastaba un cuadro de 16,2 ms o un cambio de hilo a destiempo para saltarse el siguiente, y eso es un tirón. Ahora solo se
  salta cuando de verdad vamos atrasados: quedan menos de 20 ms de sonido en cola o, sin sonido, el reloj va más de un cuadro por
  delante.
- **El contador:** decía los cuadros emulados por segundo, aunque no se vieran. Ahora dice los que se pintan. En QEMU sin
  aceleración, con cuatro máquinas a la vez, el cartucho de 80 sprites muestra 16, y antes habría marcado 60.
- **Medias imágenes:** el hilo de la consola escribía la imagen mientras la ventana la pintaba, y a veces salía media imagen de un
  cuadro y media del siguiente. Ahora escribe en una segunda imagen y la cambia por la de delante, ya entera, con un cerrojo. La
  ventana pinta con el mismo cerrojo.

Esto vale para todas las consolas, no solo para la Mega Drive.

## Lo que se revisó y estaba bien

- Las cuentas de reloj: 3420 ciclos maestros por línea, 68000 a MCLK/7, Z80 a MCLK/15 y 262 o 313 líneas por cuadro.
- La interrupción V, 788 ciclos maestros después de empezar la línea 224.
- Los tiempos de la 68000 en las instrucciones habituales.
- La cesión del bus al Z80.

Hay cosas que no se emulan, pero todas hacen la consola un poco más rápida, nunca más lenta:

- la cola de escritura del VDP;
- las esperas de la 68000 cuando el Z80 lee su memoria;
- el indicador de ocupado del YM2612;
- dos ciclos de menos en `ADDQ.L` sobre registros de dirección.

## Pruebas

- `test_md_718` (nueva):
  - el cartucho de 80 sprites avanza un cuadro de juego por cada cuadro de la consola, y a su 68000 le queda casi todo el cuadro;
  - la DMA cuesta lo debido en el borrado, con imagen, con la imagen apagada, hacia VRAM o CRAM, en 32 y en 40 columnas, y cuando
    empieza en el borrado y sigue con imagen;
  - la imagen de los 80 sprites, por su huella.

  Con el código anterior, 7 de estas comprobaciones fallan.
- `test_md_372`, `test_32x_711`, `test_mcd_716`, `test_mdapp_372` y el fuzzer de la Mega Drive (con este cartucho incluido).
- En QEMU, `prueba_consolas_577` añade este cartucho y comprueba el contador de cuadros pintados: 197 de 197.

El cartucho está en `tests/asm/md_718.s`. Se reensambla con `python3 tests/asm/md_718_hace.py carpeta`, que pone el código en
`tests/md_rom_718.py`.
