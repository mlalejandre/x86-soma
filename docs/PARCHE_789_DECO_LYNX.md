# Parche 789: el Deconstructor completo (16): Atari Lynx

Marca: `SOMA_789_DECO_LYNX`. Decimosexto de la serie «el Deconstructor completo»: el Atari Lynx entra en el Deconstructor con todo
lo de los parches anteriores. El Lynx es distinto de las demás consolas: no ejecuta nada desde el cartucho. Lo lee byte a byte por un
puerto de Suzy (`$FCB2`) y lo copia a la RAM; el primer trozo va cifrado y lo descifra la consola al encender.

## Lo que sale

```
juego.txt        la cabecera del .lnx (nombre, fabricante, páginas, giro de la pantalla) y la ficha
mapa.txt         consola: lynx; cpu: 65sc02
codigo/cabecera.asm   los 64 bytes de la cabecera del .lnx (si la hay; un volcado .lyx no la tiene)
codigo/cart_XX.asm    el cartucho por cada 64 KB, con los trozos que se copian a la RAM (rom y org) y su código
codigo/cargador.txt   el primer cargador, descifrado (solo para leer)
tiles/sprite_XXXXX.png   los sprites que pinta Suzy (en grises), editables; a veces con su .bin al lado
fotos/, musica/ (WAV), cobertura.txt (con la lista de trozos), vista_previa.png
```

## De dónde sale cada instrucción

lynx.c avisa de cada instrucción (`deco_traza`), de cada byte que se lee del cartucho (`deco_cart`, con su sitio) y de cada sprite
que pinta Suzy (`deco_spr`, con la dirección de sus datos); los tres van fuera de la partida guardada y `lynx_carga` los pone a cero.
Cuando se ejecuta algo nuevo, sus bytes en la RAM se buscan entre lo que se ha leído del cartucho (un índice por los 4 primeros
bytes; si hay varios sitios, el leído más tarde) y lo que coincide hacia atrás y hacia delante queda como **trozo**: tantos bytes del
cartucho que acaban en tal dirección de la RAM. Si el juego carga otra cosa en el mismo sitio, la RAM ya no coincide y se busca otra
vez. Lo que se descomprime, se descifra o se hace en la RAM no está tal cual en el cartucho: va como datos, y `cobertura.txt` dice
cuántas direcciones son así.

En la carpeta, cada trozo lleva `rom` (su sitio en el archivo) y `org` (su dirección en la RAM); las etiquetas son `L03_0200` (trozo
3, `$0200`). Desde lo ejecutado se siguen los saltos y las ramas dentro del trozo y las tablas `jmp ($1234,x)`.

## El 65SC02

Es el 65C02 sin las instrucciones de bits de Rockwell (`rmb`, `smb`, `bbr`, `bbs`). `deco_huc.c` ya tenía el HuC6280 de la PC Engine
(un 65C02 con más cosas), así que `c02_dis` y `c02_ensambla` son el mismo con un filtro que no deja pasar lo de Hudson ni lo de
Rockwell: en el ensamblador, «esa instrucción no es del 65SC02 del Lynx».

## Los sprites

Los datos de un sprite son líneas (empaquetadas o literales, de 1 a 4 bits por punto) en hasta cuatro cuadrantes. `lnx_spr_lee`
los lee como Suzy (con sus rarezas: el último punto de una línea literal a 0 no se pinta, y los bits que se acaban se leen como 0)
y `lnx_spr_hace` los vuelve a hacer: cada línea, de la forma más corta que Suzy lee igual (se comprueba leyéndola). El PNG va en
grises, un gris por cada color de la paleta del sprite; el rosa es fuera de la línea. En el código:

```
    incpng "tiles/sprite_00247.png", lynx, 4, 0, 33, 8      ; bits, literal, bytes, líneas de cada cuadrante
```

Si los bytes de verdad no son los que haría SOMA (los empaquetadores de cada juego eligen otros paquetes), se guardan al lado
(`sprite_00247.bin`) y, mientras el dibujo no cambie, salen esos: el cartucho vuelve idéntico. Si se cambia, se empaqueta de
nuevo y tiene que caber en los bytes que tenía (lo que sobra va a cero: Suzy no lo lee); si no cabe, el error lo dice.

## Pruebas

- `tests/test_deco_789.c` (en `make test`): un `.lnx` con el cargador de cc65 (el cifrado y el segundo, de `tests/lynx_rom_712.py`)
  y un programa hecho con el propio ensamblador que el cargador copia a `$0200`: pone la imagen, pinta un sprite empaquetado, lee
  a mano otro trozo del cartucho a `$3000` y lo llama, y salta por una tabla `jmp ($0400,x)` a dos de sus tres pasos. Con lo que solo
  hace Opción 2 (lo encuentra la exploración) y el tercer paso. Da el mismo cartucho; el sprite sale en PNG con su `.bin`; un píxel
  cambiado se vuelve a empaquetar y Suzy lo lee con el cambio; un cambio en el código llega.
- `tests/prueba_consolas_577.py` (con `SOLO=lynx`): en QEMU, en el proceso de ring 3.

## Lo siguiente

Las demás consolas, una por parche (Neo Geo Pocket, 32X...).
