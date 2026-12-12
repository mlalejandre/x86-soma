# Parche 731 — El Deconstructor (Game Boy y Game Boy Color)

Marcador: `SOMA_731_DECONSTRUCTOR`

Un juego de la biblioteca con su ROM se puede desmontar con un botón y volver a montar. En la ficha del juego, el botón
**Deconstruir** abre una vista nueva de Consolas, *El Deconstructor*. Esa vista deja en `/usuario/deconstruidos/<juego>` una
carpeta con los datos del juego, el código en ensamblador, los gráficos en PNG, los sprites, los fondos, las paletas, las ondas y
la música. Con **Reconstruir la ROM**, la carpeta vuelve a dar la ROM:

- Sin cambios, sale idéntica, byte a byte. El Deconstructor lo comprueba antes de guardar la carpeta.
- Con cambios en un `.asm`, en un PNG, en una paleta o en una onda, sale la ROM con esos cambios.

En este parche funciona con la Game Boy y la Game Boy Color. La Mega Drive va en el parche 734 (ver al final).

Es para los juegos libres de la Juegoteca (homebrew con licencia abierta), que se bajan con un clic desde la ficha.

## Cómo se usa

1. Abre la ficha de un juego tuyo de Game Boy o Game Boy Color y pulsa **Deconstruir**. Se ven las fases:
   1. Leer la ROM.
   2. Jugar para verlo todo.
   3. Buscar los gráficos en la ROM.
   4. Desensamblar el código.
   5. El sonido.
   6. Comprobar que vuelve a dar la ROM.
   7. Guardar la carpeta.

   Cada fase tiene su barra y hay un botón **Cancelar**. Con un juego libre real tarda entre 1 y 3 segundos.
2. Al acabar se ven:
   - una vista previa (el fondo más completo y los sprites);
   - seis tarjetas: código, gráficos, sprites y fondos, paletas y ondas, música, y lo que no está en la ROM;
   - la línea «Ida y vuelta comprobada».
3. Botones:
   - **Abrir la carpeta**: la abre en Archivos.
   - **Reconstruir la ROM**: escribe `reconstruida.gb` (o `.gbc`) y dice si es idéntica a la original o cuántos trozos de sprites
     y fondos cambiaste.
   - **Jugar la reconstruida**: aparece tras reconstruir.
   - **Deconstruir otra vez**: borra la carpeta, y con ella tus cambios.
4. Si la carpeta ya existe, la vista enseña lo que hay. Esc vuelve a la ficha.

Desde la Terminal:

| Orden | Qué hace |
|---|---|
| `megadrive deconstruye <juego>` | Lo hace en segundo plano. Acepta un juego tuyo o una ruta a un `.gb`/`.gbc`. |
| `megadrive reconstruye [juego]` | Vuelve a montar la ROM desde la carpeta. |
| `megadrive deconstructor` | Dice cómo va y lo que salió. |

## La carpeta

```
/usuario/deconstruidos/
  LEEME.txt                       qué es esta carpeta
  2048gb/
    LEEME.txt                     cómo se edita cada cosa y cómo se vuelve a montar
    juego.txt                     título, consola, tamaño, CRC32, SHA-256, la cabecera, cifras y la ficha de la Juegoteca
    mapa.txt                      lo que lee el Deconstructor para montar la ROM (no se toca)
    vista_previa.png
    codigo/banco_00.asm ...       el código, un archivo por banco de 16 KiB
    tiles/rom_XXXXXX.png          cada región de gráficos de la ROM, en cuatro grises (editables)
    tiles/no_en_rom.png           tiles que se vieron pero no están tal cual en la ROM (comprimidos o generados)
    sprites/sprite_NNN.png        los sprites como se vieron, con sus colores (editables)
    fondos/fondo_NNN.png          los fondos (el mapa de 32x32 tiles) con sus colores (editables)
    vistas.txt                    de qué tile de la ROM sale cada celda de 8x8 de los sprites y los fondos
    paletas/paletas.png, pal_*.txt  las paletas de la Color que están en la ROM (editables como texto)
    sonidos/onda_*.txt, onda_vista_NN.wav  las ondas del canal 3 (editables como texto) y cómo suenan
    musica/escena_NN.vgm y .wav   la música, partida en escenas por los silencios
```

## Cómo funciona

**Jugar para verlo todo.** El núcleo de Game Boy de SOMA (`gb.c`) juega 30 segundos de partida (1.800 cuadros) con unas pulsaciones
de mando que pasan menús. Por el camino:

- se marca cada byte de la ROM que se ejecuta como código y dónde empieza cada instrucción;
- cada 6 cuadros se mira la VRAM (tiles, mapa de fondo, OAM, paletas) y la RAM de onda;
- se apuntan las escrituras a los registros de sonido con su instante.

Para esto `gb.c` gana un gancho `oye` para los registros de sonido y la función `gb_rom_dir`, que traduce una dirección del
procesador a su posición en la ROM según el banco.

**Los gráficos.** Cada tile visto se busca en la ROM (por hash y comparando los 16 bytes). Los que aparecen seguidos forman una
región de gráficos (`tiles/rom_*.png`). Las paletas de la Color y las ondas que están tal cual en la ROM también se convierten en
archivos. Para los sprites (agrupados por cercanía en la OAM) y los fondos se guarda en `vistas.txt` de qué tile sale cada celda,
con qué volteo y cómo se vio. Al reconstruir, cada celda cambiada se vuelve a convertir en tile. Si el mismo tile se dibujó
distinto en dos sitios, el error lo dice.

**El código.** Un desensamblador y un ensamblador del LR35902 comparten una sola tabla de plantillas (`deco_lr.c`). Lo
ejecutado y lo alcanzable desde ello sale como instrucciones con etiquetas (`L00_0150`); el resto sale como `db`. El ensamblador
entiende:

- etiquetas y expresiones;
- `org`, `banco`, `db`/`dw`/`dl`, `ds`;
- `incpng`, `incpal`, `incwave` e `incbin`, que meten en su sitio el PNG, la paleta o la onda.

Al montar, las sumas de la cabecera se rehacen si la ROM original las traía bien (`sumas: si` en `mapa.txt`); si no, se dejan
como estaban.

**La prueba de ida y vuelta.** Antes de guardar nada, la carpeta se monta en memoria y se compara con la ROM. Si no da la misma,
se repite: primero con saltos numéricos en vez de etiquetas, y después con todo como datos. La partida no se vuelve a jugar. Si
ni así sale, no se guarda la carpeta.

**La música.** Las escrituras a los registros de sonido se guardan en VGM 1.61 (Game Boy DMG) y la salida del núcleo de sonido en
WAV de 44.100 Hz. Se parte en escenas por los silencios de más de 1,5 segundos.

## Aislamiento (ring 3)

En x86_64, todo el trabajo lo hace el proceso `decosvc` (`src/user/decosvc.c`) en ring 3, con el ABI de `src/core/deco_abi.h`
(región compartida en `0x8020000000`):

- Recibe la ROM y la ficha, y pide escribir o leer archivos de la carpeta por trozos de 1 MiB.
- El núcleo solo atiende rutas relativas, sin `..`, con caracteres normales y de dos niveles como mucho, dentro de la carpeta del
  juego. Así que una ROM no puede escribir fuera de su carpeta.
- Si el proceso falla, la vista lo dice y el resto del sistema sigue.

En AArch64 los emuladores están en el núcleo, como hasta ahora, y el Deconstructor también; trabaja en un hilo propio. Si no hay
unidad del usuario (un SOMA sin disco, como en las pruebas de QEMU), la carpeta va a `/tmp/deconstruidos`.

## Con juegos libres de verdad

12 juegos libres de la Juegoteca, deconstruidos y reconstruidos en el anfitrión. Todos idénticos:

| Juego | Tiempo | Código | Instrucciones | Tiles editables | Sprites | Fondos | Paletas | Música |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| 2048gb | 1,1 s | 2 | 1.291 | 495 | 0 | 2 | 3 | 0 |
| 5 mazes (Master levels) | 1,2 s | 32 | 14.232 | 568 | 13 | 3 | 6 | 1 |
| 5 mazes | 1,5 s | 16 | 14.232 | 531 | 7 | 1 | 5 | 1 |
| 5 more mazes | 1,5 s | 16 | 14.447 | 603 | 11 | 2 | 5 | 1 |
| AIRPLANZ | 1,3 s | 2 | 1.175 | 225 | 0 | 2 | 2 | 0 |
| Bit Bang | 1,2 s | 2 | 2.824 | 0 (122 fuera) | 4 | 1 | 1 | 2 |
| Carazu | 1,0 s | 16 | 7.119 | 263 | 28 | 5 | 6 | 1 |
| Aevilia (GBC) | 1,0 s | 8 | 7.449 | 765 | 18 | 5 | 128 | 3 |
| Airaki | 1,0 s | 2 | 4.839 | 50 (493 fuera) | 85 | 8 | 18 | 2 |
| A Slime Travel (GBC) | 2,6 s | 16 | 17.002 | 509 | 0 | 2 | 87 | 0 |
| Big2Small | 1,4 s | 4 | 5.428 | 581 | 20 | 4 | 53 | 1 |
| Corrib75 | 1,2 s | 8 | 17.695 | 465 | 50 | 5 | 72 | 1 |

«Fuera» son tiles comprimidos en la ROM: se ven en `tiles/no_en_rom.png`, pero no se pueden editar como PNG. Su código sí está en
el `.asm`.

## Límites

- Los gráficos comprimidos no se pueden editar como PNG: el juego los descomprime con su propio código, que sí está en el `.asm`.
- Lo que no se ve en los 30 segundos de partida (niveles posteriores) queda como `db`, tanto código como gráficos. Se monta igual
  y se puede editar a mano.
- La música sale como VGM y WAV para escucharla. Para cambiarla hay que tocar los datos del motor de sonido del juego en el `.asm`.
- No se renombran las etiquetas con sentido (`L00_0150` y no `bucle_principal`). Un LLM puede leer el código y proponer nombres.

## Pruebas

- `tests/test_deco_731.c` (`make test`, con ASan), 46 comprobaciones:
  - las 3.006 formas de instrucción del LR35902, desensambladas y vueltas a ensamblar;
  - PNG de ida y vuelta, y PNG con paleta;
  - un cartucho de prueba ensamblado con el propio ensamblador, deconstruido y reconstruido idéntico;
  - un píxel cambiado en un tile, una celda en un sprite, hoja y sprite a la vez sin conflicto, una instrucción cambiada en el
    `.asm`;
  - un error con su archivo y línea;
  - una ROM con las sumas de la cabecera mal.
- `tests/test_mdapp_372.c`: 20 comprobaciones nuevas:
  - el botón en la ficha de 2048 y la vista con sus archivos;
  - la reconstruida, idéntica byte a byte;
  - un `db` cambiado, que da otra ROM;
  - las tres órdenes de la Terminal;
  - la vista mientras trabaja y Esc.

  Capturas: `731_ficha_deconstruir`, `731_trabajando`, `731_deconstructor`, `731_reconstruida`.
- `tests/prueba_consolas_577.py` (QEMU, x86_64): la Game Boy se deconstruye en `decosvc` (ring 3) y se reconstruye idéntica.

## Siguiente

- 732: arreglos de Consolas.
  - Una sola carpeta de ROM.
  - La carátula, a mano.
  - Que arrancar con muchas ROM no bloquee el sistema.
- 733: descargas del navegador y Gestor de descargas.
- 734: el Deconstructor de Mega Drive:
  - desensamblador y ensamblador del 68000 con ida y vuelta exacta;
  - tiles de 4 bpp y paletas de la CRAM;
  - VGM del YM2612 y el SN76489, y las muestras del DAC.
