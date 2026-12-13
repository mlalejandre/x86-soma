# Parche 774: el Deconstructor completo (1): Game Boy, explorar por ramas y seguir todo el código

Marca: `SOMA_774_DECO_COMPLETO`. El primero de la serie «el Deconstructor completo» que pidió el autor (ver CLAUDE.md, «Lo
siguiente»). Hasta ahora el Deconstructor jugaba 30 segundos fijos y solo sacaba como código lo que se veía al principio.

## Lo que cambia (Game Boy y Game Boy Color)

**1. Explorar por ramas.** Después de los 30 segundos de siempre se sigue jugando, con partidas guardadas:

- se guarda la partida al acabar los 30 segundos (la primera rama);
- a tramos de 4 segundos se carga la rama que más ha dado (por cada vez que se ha usado) y se juega con pulsaciones al azar
  (cruceta, A, B, Start, Select y combinaciones; cada una de 4 a 31 cuadros);
- si en un tramo se ejecuta código nuevo, ahí se guarda otra rama (hasta 12 a la vez; cuando no caben, sale la que menos da);
- se para tras 3 minutos de partida o 12 tramos seguidos sin nada nuevo.

Las pulsaciones salen de una semilla hecha con la ROM: para el mismo juego, siempre las mismas (la carpeta sale igual cada vez).
Lo que suena se graba solo en los 30 segundos; mientras se explora se siguen mirando los tiles, sprites, fondos y paletas.

**2. Seguir el código sin ejecutarlo**, desde lo ejecutado y desde los vectores de interrupción ($40-$60):

- **bancos**: `ld a, n` seguido de `ld [$2000-$3FFF], a` dice qué banco queda en $4000-$7FFF, y las llamadas y saltos de
  después van a ese banco (`call L02_4000`);
- **tablas de saltos**: un `jp hl` con un `ld hl, tabla` poco antes: cada palabra de la tabla que lleva a algo que parece
  código es una entrada (como mínimo 2);
- **despachadores**: una rutina (o un `rst`) que saca la dirección de vuelta de la pila y acaba en `jp hl` lleva detrás de
  cada llamada una tabla, no instrucciones (antes salía como basura desensamblada);
- lo ejecutado se sigue de abajo arriba, para leer cada tramo desde su principio (con su banco y su `ld hl`).

Las tablas salen en el `.asm` como `dw L00_018A    ; tabla de saltos`. Lo que no parece código (un `rst $38` de relleno, la
cabecera, códigos que no existen) no se toma.

**3. `cobertura.txt`** en la carpeta: cómo se jugó (cuadros, tramos, ramas, cuánto se ejecutó en los 30 s y cuánto más
explorando), lo que se siguió sin ejecutar (instrucciones, cambios de banco, tablas y entradas) y, de toda la ROM y banco a
banco, qué parte es código, tablas, gráficos, paletas y ondas o datos sin saber, cuánto es relleno y cuánto se ejecutó. La tarjeta
«Código» de la vista dice también el porcentaje ejecutado.

Sigue saliendo idéntica: la ida y vuelta se comprueba igual que antes.

Con 2048 (de la Juegoteca), en el anfitrión: 2,3 s en total; 1.869 bytes ejecutados (6 de ellos explorando) y 108 instrucciones
más encontradas siguiendo el código. En QEMU, el cartucho de prueba se desmonta en `decosvc` en menos de 30 s.

## Lo siguiente de la serie

Sacar como gráficos editables las zonas de datos que lo parezcan (Game Boy); después la Mega Drive con lo mismo, y luego una
consola por parche (NES, Master System y Game Gear, Super Nintendo...).

## Cómo está hecho

Todo en `src/apps/deco_gb.c`:

- `un_cuadro` (un cuadro apuntando lo ejecutado) y `explora` (las ramas, con `gb_estado_guarda`/`gb_estado_carga`).
- `marca_codigo` con `traza` (un camino, con el banco y el último `ld hl`), `despachador`, `lee_tabla` y `parece_codigo`.
  Los destinos que solo se saben por el banco se apuntan por instrucción (`destino_apunta`/`destino_de`) para poner las
  etiquetas.
- `hace_codigo` escribe las palabras de tabla (`tabla_en`) y cuenta cada byte para `cobertura()`.
- `md_deco.inc`: el texto de la vista y el porcentaje ejecutado.

## Pruebas

- `tests/test_deco_774.c` (en `make test`, con ASan): un cartucho de 64 KB con MBC1 hecho con el propio ensamblador, con código
  al que solo se llega pulsando Select (por un `jp hl` calculado), una tabla de `jp hl` de la que solo se usa la primera entrada,
  un despachador en `rst $28` y una llamada a otro banco por un camino que no se toma. Todo sale como instrucciones (las tablas,
  como `dw` con etiquetas), `cobertura.txt` lo cuenta y la carpeta vuelve a dar la ROM.
- `tests/test_deco_731.c` sigue igual (46 comprobaciones).
- `tests/prueba_consolas_577.py` (QEMU, `SOLO=gb`): se deconstruye en ring 3 y se reconstruye idéntica.

## También

`tools/github_check.py` copiaba el árbol a sus copias con la fecha del original (`copy2`). Si un archivo volvía a una versión
anterior (comprobar dos parches seguidos desde dos copias del árbol), quedaba más viejo que su `.o` y `make` no lo recompilaba:
salía un «undefined reference» falso (pasó con el 773 y gcc 15). Ahora lo que cambia se copia con la fecha de ahora, y lo que es
igual solo toma la fecha del original.
