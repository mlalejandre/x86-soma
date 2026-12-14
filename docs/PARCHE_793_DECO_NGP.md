# Parche 793: el Deconstructor completo (20): Neo Geo Pocket

Marca: `SOMA_793_DECO_NGP`. Vigésimo de la serie «el Deconstructor completo»: la Neo Geo Pocket y la Pocket Color entran en el
Deconstructor con todo lo de los parches anteriores, jugadas con la BIOS propia de SOMA. Su procesador, el TLCS-900/H de Toshiba,
necesitaba uno nuevo: `deco_t900.c`.

## El TLCS-900/H (`deco_t900.c`)

Sigue a `tlcs900.c`: una instrucción es un prefijo que dice el operando «A» (un registro o una dirección de memoria) y su tamaño,
y un segundo byte con la operación (leer de memoria, escribir en memoria o con registro); o un solo código (`0x00-0x7F`, LDX, SWI).
El texto, para que cada uno diga unos bytes concretos:

- registros: `a`, `wa`, `xwa`...; con su código completo (los prefijos C7, D7, E7 y los de `(r32+r8)`): `r_e1`, `rw_e0`, `rx_10`;
- memoria: `(xhl)`, `(xhl+$12)` (8 bits), `($12)`, `($1234)`, `($123456)`, `(rx_e0)`, `(xhl+$1234)` (16 bits), `(xhl+a)`,
  `(xhl+wa)`, `(pc+$1234)`, `(-xhl:2)` y `(xhl+:2)` (antes y después, de 1, 2 o 4);
- el tamaño en la palabra cuando no lo dice un registro: `ld.b ($1234), $12`, `push.w (xhl)`;
- los saltos relativos con su destino (`jr nz, $201234`, o con etiqueta); la condición siempre (`jr t, ...`);
- las dos formas de lo mismo, distintas: `ld.d` (`ld r, R` con el destino en el prefijo), `ld_p`/`push_p`/`pop_p` (la forma con
  prefijo de lo que tiene un código corto) y `ld_s` (la de leer de `(nn)`).

El ensamblador no lleva tablas propias: la primera vez desensambla cada segundo byte de cada clase con el operando A como `@` y
los ordena por su forma sin los números; para una línea prueba a poner cada operando como A, busca la forma, rellena los números y
se queda con la que desensamblada da el mismo texto. Con 300.000 instrucciones al azar, todas vuelven a sus bytes; y el largo de
cada una es el que lee el emulador.

## Lo que sale

```
juego.txt        la cabecera (nombre, número, versión, de color o no, el arranque de $1C) y la ficha
mapa.txt         consola: ngp; cpu: tlcs900
codigo/ngp_XX.asm   el cartucho por cada 64 KB: cada trozo con rom y org ($200000; $800000 el segundo chip); etiquetas L00_200040
tiles/rom_XXXXXX.png   las casillas de la memoria de vídeo que están en el cartucho (formato nuevo `ngp`: una palabra por fila)
fotos/, musica/ (WAV), cobertura.txt, vista_previa.png
```

ngp.c avisa de cada instrucción (`deco_traza`). Lo del cartucho va a su sitio directamente; lo que se ejecuta en la RAM
(`$4000-$7FFF`) se busca en el cartucho, como en el Lynx. La reconstruida es `.ngc` si la cabecera dice que es de color.

## Pruebas

- `tests/test_deco_793.c` (en `make test`): el TLCS-900/H con 300.000 instrucciones al azar y el cartucho de prueba de
  `tests/ngp_rom_713.py`: da el mismo cartucho con el código en `$200040` y las etiquetas de los saltos; un cambio llega.
- `tests/prueba_consolas_577.py` (con `SOLO=ngpc`): en QEMU, en el proceso de ring 3.

## Lo siguiente

Las de disco, una por parche (Neo Geo CD, Mega CD).
