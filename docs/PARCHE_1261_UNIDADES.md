# Parche 1261: D: y S: aparecen solas en cualquier DOS

<!-- SOMA_1261_UNIDADES -->

Va encima del 1260. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

El Pentium MMX no veía el CD (D:) ni la carpeta compartida (S:). Las ponía un programa, `S.COM`, que se cargaba con una línea del `AUTOEXEC.BAT` del disco C:. Esa línea solo se escribía al encender, y solo si ya había un `AUTOEXEC.BAT`. Por eso no estaban:

- en un disco recién instalado, hasta apagar y volver a encender;
- arrancando de un disquete;
- con Windows 95, que puede no traer `AUTOEXEC.BAT`.

Ahora las pone el BIOS de SOMA PC, en cuanto hay un intérprete de órdenes. No hace falta tener nada en C:, y vale también arrancando de un disquete.

## Las letras

- El CD va en la primera letra libre desde D:.
- La carpeta va en S: si DOS llega a la S (`LASTDRIVE=Z` en `CONFIG.SYS`, que SOMA sigue añadiendo cuando puede). Si no, en la última libre, que suele ser **E:**.
- Los botones de abajo enseñan la letra de verdad, y un aviso la dice cuando no es la de siempre.

`S.COM` sigue valiendo. Si está en `AUTOEXEC.BAT`, dice que ya estaba puesto.

## Cómo está hecho

- `tests/asm/pc_s_rom_1261.asm`: lo mismo que `S.COM`, pero en la ROM (F000:DA00).
- `pcn_vigila` (`src/apps/pc_red.c`): engancha INT 2Fh e INT 28h una vez, cuando ya hay intérprete. Se instala cuando COMMAND.COM pregunta por una orden o espera una tecla, que es cuando se puede llamar a DOS.

## Comprobado

- `test_pc_red_1205` con FreeDOS, sin `S.COM` cargado: la carpeta sale sola, se lee, se escribe, se copia y se borra. Con `LASTDRIVE=Z` y sin él.
- **Sin comprobar**: con MS-DOS 6.22 ni con el DOS de Windows 95. Hace falta DOS 4 o posterior.

## Archivos protegidos

No toca ninguno.
