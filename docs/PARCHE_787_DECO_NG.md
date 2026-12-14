# Parche 787: el Deconstructor completo (14): Neo Geo

Marca: `SOMA_787_DECO_NG`. Decimocuarto de la serie «el Deconstructor completo»: la Neo Geo entra en el Deconstructor con todo lo de
los parches anteriores. Un juego de Neo Geo es un `.neo`: una cabecera de 4 KB y detrás sus ROM: P (el programa del 68000), S (la
capa fija), M (el programa del Z80, el del sonido), V1 y V2 (las muestras ADPCM del YM2610) y C (los sprites). `deco_ng.c` toma el
68000 de la Mega Drive (`deco_md.c`) y el Z80 de la Master System.

## Lo que sale

```
juego.txt        nombre, fabricante, año y NGH del .neo, el tamaño de cada ROM
mapa.txt         consola: ng; cpu: 68000
codigo/cabecera.asm   los 4 KB de la cabecera del .neo
codigo/p_XX.asm  la ROM P por trozos de 64 KB, con su dirección: el primer mega en $000000 y el segundo en $200000
codigo/p_bancos.asm   el resto de P (los bancos que el juego cambia en $200000), tal cual en datos/p_bancos.bin
codigo/m.asm     la ROM M, el Z80 (con la directiva nueva "cpu z80")
codigo/s.asm, c.asm, v.asm   meten la capa fija, los sprites y las muestras
tiles/fija_XX.png     la capa fija entera (letras de 8x8, 16 colores en grises), 1024 letras por hoja
tiles/sprites_XXX.png los sprites enteros (trozos de 16x16), 1024 por hoja
muestras/v1.bin, v2.bin   las muestras, tal cual
fotos/, musica/ (WAV), cobertura.txt
```

## La BIOS del jugador

Como la ColecoVision (parche 785), la Neo Geo no arranca sin su BIOS, y SOMA no trae ninguna: se busca como en Consolas
(`busca_bios(&EMU_NG, ...)`, con el modo AES o MVS que tengas elegido) y va al proceso aislado detrás de la ficha. `deco_pide_bios`
ahora da primero las BIOS libres de SOMA por su nombre y, si no es una de ellas, la del jugador que mandó el núcleo. Sin BIOS, el
error lo dice. Los juegos con la ROM P en el orden de bytes de MAME (las palabras al revés) no se desmontan todavía.

## El 68000

La ROM P se ve en dos sitios: el primer mega en `$000000` y el segundo en `$200000`. El Deconstructor la mira como la ve el 68000:
un espacio de `$000000` a `$2FFFFF` con un hueco entre `$100000` y `$200000` que no se escribe, así que todo lo de la Mega Drive
(seguir el código desde lo ejecutado, las tablas de direcciones, de desplazamientos y de `bra.w`, los vectores) vale tal cual. Además
se siguen las cuatro entradas de la cabecera de la Neo Geo (`$122` USER, `$128` PLAYER_START, `$12E` DEMO_END, `$134` COIN_SOUND),
que son saltos `jmp`. `ng.c` avisa de cada instrucción del 68000 (`deco_traza`) y del Z80 (`deco_ztraza`); los dos, fuera de la
partida guardada (`ng_carga` los pone a cero).

## El Z80

De la ROM M, la parte fija (`$0000-$7FFF`) se sigue desde lo ejecutado y desde los vectores (`$0000` el arranque, `$0038` la
interrupción del YM2610, `$0066` la NMI: las órdenes del 68000), con etiquetas `M_XXXX`. El resto (los bancos) va como datos. Para
mezclar los dos procesadores en una carpeta, deco.c tiene la directiva `cpu z80` / `cpu 68000`; cada archivo empieza con el de la
consola.

## Los gráficos

S y C son todo gráficos, así que salen enteros (no hace falta buscarlos), con dos formatos nuevos de `incpng`: `neofix` (8x8, 4
bits, 32 bytes en columnas de dos píxeles: la capa fija) y `neospr` (16x16, 4 bits, 128 bytes: C1 y C2 entrelazadas, la mitad
derecha primero). Un píxel cambiado en una hoja vuelve a su sitio en la ROM.

## Pruebas

- `tests/test_deco_787.c` (en `make test`, con la BIOS y el Z80 del juego de prueba de `tests/ng_rom_692.py`): un `.neo` hecho
  aquí, con la ROM P escrita con el ensamblador del 68000: sus vectores (la VBL y el temporizador, que se reconocen en `$3C000C`),
  la cabecera NEO-GEO con el salto USER y un programa que lee el mando. Con lo que solo hace el botón D (lo encuentra la exploración),
  un estado al que no se llega en una tabla de direcciones, un caso imposible en una de desplazamientos y otro en una de `bra.w`, un
  trap que nadie llama y la entrada USER. Da el mismo `.neo`; las letras y los sprites salen en PNG; un píxel cambiado en un sprite
  cambia sus 4 bytes en la ROM C; un cambio en el código llega; sin BIOS, el error.
- `tests/prueba_consolas_577.py` (con `SOLO=neogeo`): en QEMU, en el proceso de ring 3, con el juego y la BIOS de prueba.

## Lo siguiente

Las demás consolas, una por parche (WonderSwan, Lynx, Neo Geo Pocket, 32X...).
