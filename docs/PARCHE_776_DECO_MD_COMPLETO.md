# Parche 776: el Deconstructor completo (3): Mega Drive

Marca: `SOMA_776_DECO_MD_COMPLETO`. Tercero de la serie «el Deconstructor completo»: lo que la Game Boy ganó en el 774 y el 775,
ahora en la Mega Drive (`src/apps/deco_md.c`).

## Explorar por ramas

Tras los 30 segundos de siempre (1.800 cuadros con pulsaciones a ratos), el juego se sigue jugando a trozos de 4 segundos:

- se parte de una partida guardada (`md_estado_guarda`/`md_estado_carga`): la que más código nuevo ha dado, y un trozo de cada
  dos, la última que se guardó (la que más lejos ha llegado);
- en cada trozo, pulsaciones al azar de 4 a 32 cuadros (botones sueltos, con dirección, A+B+C, START...). El azar sale de la ROM
  (tamaño y suma de la cabecera): la misma ROM se deconstruye siempre igual;
- si aparece código que no se había ejecutado, se guarda la partida justo en ese cuadro (no al final del trozo, cuando a lo mejor
  ya se ha perdido): es una rama nueva. Hay 12 como mucho; si no cabe, sustituye a la que menos da;
- se para a los 3 minutos (10.800 cuadros) o tras 12 trozos seguidos sin nada nuevo. Sin sonido (la música es la de los 30 s).

Las fotos de la memoria de vídeo siguen saliendo mientras tanto (cada 12 cuadros), así que los tiles, sprites y fondos de lo que
se alcanza explorando también salen editables.

## Seguir el código sin ejecutarlo

Antes solo se seguía desde lo ejecutado. Ahora:

- lo ejecutado se recorre **en orden**, cada tramo como se escribió (así se sabe qué tabla hay en cada registro aunque el `lea`
  esté antes del bucle);
- después, los **vectores** del 68000 (excepciones, interrupciones, TRAP...) que llevan a código no ejecutado;
- y lo que se va encontrando: destinos de saltos y llamadas, y las **tablas de saltos**:

| patrón | tabla |
|---|---|
| `lea tabla(pc),an` / `lea (tabla).l,an` / `movea.l #tabla,an` … `movea.l d(an,xn),am` … `jmp (am)` / `jsr (am)` | de direcciones: `dc.l L_…` |
| `movea.l tabla(pc,xn),am` … `jsr (am)` | de direcciones |
| `move.w tabla(pc,xn),dm` … `jmp base(pc,dm.w)` (o con `d(an,xn)`) | de desplazamientos: `dc.w L_…-L_base` |
| `jmp tabla(pc,xn)` sin lo anterior | de `bra.w` (o `jmp (x).l`) seguidos: son instrucciones |

`cmpi.w #n,dn` (o `cmp.w`) poco antes dice cuántas entradas hay (n+1). Si no, la tabla se acaba en la primera entrada que no
vale, donde empieza el código al que salta o a las 256. Una entrada vale si lleva a algo que se puede escribir como instrucción
(texto que vuelve a dar los mismos bytes); en las de direcciones, además, a algo que empieza como una rutina (ya ejecutado, tras
un `rts`/`rte`/`bra`/`jmp`, o un `link`/`movem`), para no tomar por tabla una lista de punteros a textos. Una llamada olvida
d0-d1/a0-a1 (los que el C de la Mega Drive no guarda); cualquier otra escritura en un registro, también.

Lo encuentra en los ejemplos de SGDK (el `switch` de gcc: `move.w tabla(pc,d0.l),d0` / `jmp 2(pc,d0.w)`; la tabla de 256
`bra.w` del descompresor LZ4W) y en el cartucho de la prueba.

En el `.asm`, las tablas van con su etiqueta delante y un comentario:

```
L_000456:
    ; tabla de saltos (11 desplazamientos)
    dc.w L_00047A-L_000456
    dc.w L_0004C2-L_000456
```

## Los gráficos que no se vieron

Como en la Game Boy (775), entre lo que no es código, tabla, otra región ni se ejecutó, se buscan zonas con forma de tiles, aquí
de 4 bits por píxel (32 bytes, dos píxeles por byte). Se ajustó con ROM reales: los ejemplos compilados de SGDK (licencia MIT;
no están en el repositorio), buscando sus PNG en la ROM para saber qué era de verdad un gráfico.

Un tile lo parece si:

- casi ningún píxel está solo: como mucho 12 de 64 sin otro de su color al lado, arriba o abajo; de los que no son el color 0,
  como mucho uno de cada cuatro, y como mucho la mitad si no se cuenta el de su mismo byte (dos píxeles iguales en un byte, `$11`,
  salen solos en los datos);
- 12 colores o menos, y no todas las filas iguales;
- y no es: un texto (casi todo ASCII y con letras de todo tipo; un dibujo con los colores 2 a 7 también es ASCII), una tabla de
  bytes con signo pequeños (velocidades, choques: `$00 $01 $FF $FE`), un mapa de tiles (palabras seguidas: `$2001 $2002...`) o
  palabras pequeñas (las columnas 0 y 4 fijas). Un tile casi vacío (24 bytes a `$00` o a `$FF`) no cuenta ni a favor ni en contra.

Una zona: 8 o más seguidos, 3 de cada 4 que lo parecen, sin 3 seguidos que no, dentro del mismo archivo de 64 KB, y además:

- tan parecida en vertical como en horizontal (los datos de bytes se parecen más en horizontal);
- con filas repetidas (al menos 8 de cada 100): lo comprimido (que en la Mega Drive abunda: los gráficos de SGDK suelen ir en
  LZ4W) parece un dibujo pero no repite nada, y sacarlo como PNG sería ruido.

Se prueban las 16 posiciones (los tiles van seguidos desde el principio de la zona, que va en dirección par). Cada zona sale como
`tiles/parece_XXXXXX.png` y en el `.asm` como `incpng "tiles/parece_XXXXXX.png", 4bpp, N` tras `; parecen gráficos: no se vieron
al jugar`. Si no lo era, la ROM sale igual.

## cobertura.txt

Como en la Game Boy: cómo se jugó (30 s y lo explorado: cuadros, trozos, ramas, bytes ejecutados en cada parte), lo que se siguió
sin ejecutarlo (instrucciones, vectores, tablas y entradas), y cuánto de la ROM es código, tablas, gráficos, paletas o datos; luego
archivo a archivo (`rom_00.asm`, `rom_01.asm`...). `juego.txt` dice lo explorado y `LEEME.txt` explica `cobertura.txt` y
`tiles/parece_*.png`.

## Pruebas

`tests/test_deco_776.c` (en `make test`): un cartucho de 128 KB ensamblado con el propio ensamblador, con lo que los 30 segundos
no ven: una rutina a la que solo se llega con A+B+C a la vez (y que carga 8 tiles: salen como `tiles/rom_` porque se vieron
explorando), un estado que nunca se alcanza en una tabla de direcciones, un caso imposible en una tabla de desplazamientos con
`cmpi.w #3`, otro en una tabla de `bra.w`, la rutina del vector de TRAP #0, 16 tiles que no se cargan nunca y otros 8 detrás de los que sí
(salen como `parece`), y un texto y un mapa de tiles que no deben salir. La carpeta vuelve a dar la misma ROM.

Con los ejemplos de SGDK (basics/image, benchmark, gentris, platformer, sonic, joy-test, pacman, tmx-map) todas salen idénticas;
la exploración añade código en los que tienen menús o niveles (gentris, pacman, tmx-map, platformer).

## Lo siguiente

Una consola por parche con lo mismo: NES, Master System y Game Gear, Super Nintendo...
