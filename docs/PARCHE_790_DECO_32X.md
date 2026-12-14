# Parche 790: el Deconstructor completo (17): 32X

Marca: `SOMA_790_DECO_32X`. Decimoséptimo de la serie «el Deconstructor completo»: el 32X entra en el Deconstructor con todo lo de
los parches anteriores. Un juego del 32X lleva dos programas en la misma ROM: el de la 68000 (la Mega Drive) y el de los dos SH-2,
que lo ejecutan desde la ROM (`$02000000`) o, casi siempre, desde la SDRAM (`$06000000`), adonde la BIOS lo copia al arrancar (lo
dice la cabecera del 32X en `$3D4`). Hacía falta un procesador nuevo: `deco_sh2.c`.

## Lo que sale

```
juego.txt        la cabecera de Sega y la del 32X (qué copia la BIOS a la SDRAM y dónde empiezan los SH-2), la suma
mapa.txt         consola: 32x; cpu: 68000 y sh2; sumas: si
codigo/rom_XX.asm   la ROM por cada 64 KB: cada trozo con "cpu 68000" o "cpu sh2", rom y org
tiles/rom_XXXXXX.png   las casillas de la Mega Drive que están en la ROM (4bpp)
fotos/, musica/ (WAV: la Mega Drive y el PWM), cobertura.txt (con la lista de trozos), vista_previa.png
```

## De dónde sale cada instrucción

La 68000 avisa de cada instrucción (`deco_traza` de md_core.c) y ahora también los SH-2 (`deco_traza` de sh2.c, en `sh2_paso` y
`sh2_corre`, fuera de la partida guardada). Cada una se lleva a su byte de la ROM: la 68000 por la ventana en que la ve (`$000000`,
`$880000` o el banco de `$900000`); los SH-2 por `$02000000`. Si se ejecuta en la SDRAM o en la RAM de la 68000, sus bytes se buscan
en la ROM como en el Lynx (parche 789), empezando por el trozo que copia la BIOS. Las ranuras de retardo de los saltos del SH-2 no
pasan por `sh2_paso`: se apuntan con el salto. Cada instrucción queda con su procesador y la diferencia entre su dirección y su sitio
en la ROM; las seguidas que comparten las dos son un **trozo** (etiquetas `L03_06000400`).

## El SH-2 (`deco_sh2.c`)

Todas sus instrucciones son de 16 bits, así que el ensamblador no lleva tablas: la primera vez desensambla las 65536, las agrupa por
la forma del texto sin los números (`mov.l @($,pc), r3`) y, para una línea, prueba las de su grupo hasta dar con el mismo texto. Los
saltos y las cargas relativas a `pc` sacan su campo de la dirección (y se comprueba igual). La ida y vuelta de las 65536, en tres
direcciones distintas, es exacta. El texto: `mov.l @(L03_06000414,pc), r0` (lo que se carga, con etiqueta), `bra $06000200`,
`add #-$01, r4`, `mov.l r1, @($0C,r4)`. En deco.c, `cpu sh2` (`ENS_SH2`).

Lo que cargan los `mov.l @(...,pc)` va como datos con su etiqueta; si es la dirección de una rutina de ese trozo (casi siempre algo
que se llama con `jsr @r0`), sale como `dl L03_0600079C` y la rutina se sigue aunque no se haya ejecutado.

## Pruebas

- `tests/test_deco_790.c` (en `make test`), con el cartucho de prueba del 32X (`tests/s32x_rom_711.py`): da la misma ROM; la 68000
  en `$000400` y `$880412` y los SH-2 en `$06000400`; un cambio en el código de cada procesador llega y la suma se rehace.
- `tests/prueba_consolas_577.py` (con `SOLO=32x`): en QEMU, en el proceso de ring 3.

## Lo siguiente

Las demás consolas, una por parche (Neo Geo Pocket...).
