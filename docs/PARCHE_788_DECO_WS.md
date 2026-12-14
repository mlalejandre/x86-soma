# Parche 788: el Deconstructor completo (15): WonderSwan

Marca: `SOMA_788_DECO_WS`. Decimoquinto de la serie «el Deconstructor completo»: la WonderSwan y la WonderSwan Color entran en el
Deconstructor con todo lo de los parches anteriores. Su procesador es el NEC V30MZ (un 80186 de 16 bits, con segmentos), así que
hacía falta uno nuevo: `deco_v30.c` desensambla y ensambla sus instrucciones; `deco_ws.c` hace la carpeta.

## Lo que sale

```
juego.txt        la cabecera de los últimos 16 bytes (el salto del arranque, editor, número, Color o no, memoria de partidas,
                 vertical u horizontal, la suma) y la ficha
mapa.txt         consola: ws; cpu: v30; sumas: si (si la ROM original traía bien su suma)
codigo/banco_XX.asm   un archivo por banco de 64 KB, con la IP en que se ejecuta (org); etiquetas L03_1234 (banco 3, IP $1234)
tiles/rom_XXXXXX.png  las casillas que están en la ROM: 2bpp (4 grises), sms (4 bits en planos) o 4bpp (empaquetadas) en la Color
fotos/, musica/ (WAV), cobertura.txt (banco a banco), vista_previa.png
```

La ROM reconstruida se llama `reconstruida.ws`, o `reconstruida.wsc` si la cabecera dice que es de la Color. Al montar, la suma de
los dos últimos bytes se rehace (si la original estaba bien), así que un cambio en el código o en un PNG da una ROM que arranca.

## El V30MZ (`deco_v30.c`)

`v30_dis` da el texto de una instrucción, `v30_largo` su tamaño y `v30_ensambla` la vuelve a bytes probando las formas posibles y
quedándose con la que, desensamblada, da el mismo texto: así la ida y vuelta es exacta por construcción. Para que cada texto diga
unos bytes concretos, las cifras dicen el tamaño (`$12` un byte, `$1234` dos; `-$01` con signo), `.d` marca la forma con el destino
en el registro (`add.d ax, bx`), `jmp short` el salto corto y `jmp far $F000:$0010` el lejano; los prefijos van delante en orden
(`lock`, `rep`, el segmento: `es: movsb`). Las formas que el ensamblador no puede distinguir (las redundantes, como `80` con `al`)
salen como datos. Probado con un millón de instrucciones al azar: todas las que desensambla vuelven a sus mismos bytes. Las
etiquetas se buscan tal como están escritas (mayúsculas incluidas).

## Cómo se juega y se sigue el código

ws.c avisa de cada instrucción (`deco_traza`, con CS e IP; fuera de la partida guardada: `ws_carga` lo pone a cero) y
`ws_rom_dir` dice de qué byte de la ROM sale una dirección de 20 bits, según los bancos elegidos en los puertos `$C0-$C3`. Así se
sabe, por banco, en qué IP se ejecuta (casi siempre `$0000`) y qué banco se vio en cada ventana de 64 KB. Desde lo ejecutado se
siguen los saltos cercanos (en el mismo banco) y los lejanos (`jmp far`, `call far`: por lo que se vio al jugar o por la ventana),
el salto del arranque (`$FFFF0`) y las tablas de saltos `jmp/call word [bx+tabla]` (también con `cs:`), cuyas entradas son IP del
mismo banco. Se juega 30 segundos con los botones a ratos y luego se explora por ramas con las dos cruces, A, B y Start.

## Los gráficos

Cada 6 cuadros se miran las casillas de la memoria de vídeo: las de 2 bits (`$2000`) y, en el modo de 16 colores de la Color,
las de 4 (`$4000`, en planos o empaquetadas según el puerto `$60`). Las que están tal cual en la ROM salen en hojas PNG editables.

## Pruebas

- `tests/test_deco_788.c` (en `make test`): un cartucho de 256 KB hecho con el propio ensamblador del V30MZ. El banco 3 (el del
  arranque) copia 8 casillas del banco 0 por la ventana `$40000`, llena el plano y enciende la pantalla; en cada retrazado llama
  lejos al banco 1 (`call far $5000:$0000`), que salta por una tabla `call word cs:[bx+$0100]` a dos de sus cuatro pasos. Con lo que
  los 30 segundos no ven: lo que hace la cruz Y (lo encuentra la exploración), los otros dos pasos y un salto que nunca se da. Da la
  misma ROM; un píxel cambiado en la hoja va a sus bytes; un cambio en el código llega; la suma se rehace.
- `tests/prueba_consolas_577.py` (con `SOLO=ws,wsc`): en QEMU, en el proceso de ring 3.

## Lo siguiente

Las demás consolas, una por parche (Lynx, Neo Geo Pocket, 32X...).
