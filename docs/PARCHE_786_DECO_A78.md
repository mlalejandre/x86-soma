# Parche 786: el Deconstructor completo (13): Atari 7800

Marca: `SOMA_786_DECO_A78`. Decimotercero de la serie «el Deconstructor completo»: el Atari 7800 entra en el Deconstructor con todo
lo de los parches anteriores (explorar por ramas, seguir el código sin ejecutarlo, las tablas de saltos y `cobertura.txt`). El
procesador es un 6502, así que el desensamblador y el ensamblador son los de la NES; lo nuevo es MARIA, su chip de vídeo, que guarda
los gráficos de una manera que no se parece a ninguna otra consola.

## Lo que sale

```
juego.txt        tamaño, CRC, SHA-256, la cabecera .a78 (el título interno y el tipo) y si es un SuperGame
mapa.txt         consola: a78; cpu: 6502; las hojas de gráficos
codigo/cabecera.asm   los 128 bytes de la cabecera .a78, como datos (si la tiene)
codigo/banco_XX.asm   el programa, un archivo por banco (16 KB; los cartuchos pequeños, enteros), con la dirección en que se ve
tiles/paginas_XXXXX.png   las hojas de gráficos que leyó MARIA
fotos/           cuatro fotos de la pantalla (solo para ver)
musica/          escenas en WAV
cobertura.txt    banco a banco
```

## Las páginas de MARIA

MARIA dibuja por zonas de 8 o 16 líneas. En cada línea de una zona lee los gráficos de cada objeto en la página siguiente a la de
la línea de abajo: la dirección es la del objeto con el desplazamiento de la línea sumado a su byte alto. Así, un dibujo de 8 líneas
ocupa el mismo sitio (las mismas columnas) en 8 páginas de 256 bytes seguidas, y entre sus bytes, en cada página, puede haber otras
cosas. Por eso los gráficos del 7800 no se pueden cortar en tiles.

`a78.c` avisa de cada byte que lee MARIA (`deco_graf`, con el modo de escritura y el de lectura de CTRL). Al acabar de jugar, los
bytes leídos se juntan en hojas: páginas seguidas del mismo banco (16 como mucho) con las columnas que van del primer byte leído al
último. Cada hoja sale en un PNG con una fila por página, arriba la más alta (que es la primera línea que se ve en pantalla), y los
bytes de izquierda a derecha: 4 píxeles de 2 bits por byte en 4 grises (el modo 160A, el más común), o 8 de 1 bit si casi todo se
leyó en 320A. En el código, en cada página, la fila de la hoja que le toca:

```
    incpng "tiles/paginas_0D000.png", a78, 7, 20      ; la fila 7 de la hoja: 20 bytes de esta página
```

El formato nuevo `a78` (y `a78h`, de 1 bit) de `incpng` en deco.c lee esa fila del PNG y mete sus bytes. Lo que no es gráfico
dentro de esas columnas también sale en la hoja: se vuelve a montar igual. Las listas de MARIA (las zonas y los objetos) se quedan
como datos.

## Los bancos

Los cartuchos de hasta 48 KB se ven enteros, acabando en `$FFFF`. Los SuperGame (bit 1 del tipo en la cabecera, o más de 48 KB)
tienen bancos de 16 KB: el último fijo en `$C000`, el penúltimo en `$4000` (o el 0, en los de 144 KB; o RAM, si la cabecera la pide)
y los demás en `$8000`, que se eligen escribiendo en `$8000-$BFFF`. Una llamada a un banco de `$8000` se resuelve con lo que pasó al
jugar (`jsr L01_8000`). `a78_rom_dir` dice qué byte de la ROM hay en cada dirección sin leerlo.

## Jugar y seguir el código

`a78.c` avisa también de cada instrucción (`deco_traza`); los dos avisos, fuera de la partida guardada (`a78_carga` los pone a
cero). Se juega 30 segundos con la palanca, los botones y Reset a ratos, y luego por ramas, también con Select. El código se sigue
desde lo ejecutado, los vectores del final (`$FFFA` NMI, `$FFFC` arranque, `$FFFE` IRQ) y las tablas de saltos (`jmp (zp)` con el
puntero sacado de dos tablas, el truco de `rts`), como en la Atari 2600, con la página cero de RAM desde `$40`.

## Pruebas

- `tests/test_deco_786.c` (en `make test`): un SuperGame de 64 KB con su cabecera, hecho con el ensamblador del Deconstructor: el
  programa en el banco fijo de `$C000`, una lista de zonas y objetos para MARIA, dos dibujos en 160A en las páginas `$D000-$D7FF` con
  otros datos entre ellos, y una rutina en el banco 1 que se llama después de ponerlo en `$8000`. Con lo que solo hace Select (lo
  encuentra la exploración), un caso imposible en una tabla partida de `jmp (zp)` y las rutinas de NMI e IRQ que nadie llama. Da la
  misma ROM, cabecera incluida; los dibujos salen en una hoja de 8 filas y 80 píxeles; un píxel cambiado en la hoja va a su byte (en
  la página `$D700`); un cambio en el código llega a la ROM.
- `tests/prueba_consolas_577.py` (con `SOLO=a78`): en QEMU, en el proceso de ring 3, con el cartucho de `tests/a78_rom_708.py`.

## Lo siguiente

Las demás consolas, una por parche (Lynx, WonderSwan, Neo Geo...).
