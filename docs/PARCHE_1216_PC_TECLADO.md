# Parche 1216: el teclado de SOMA PC, para el instalador de MS-DOS 6.22

<!-- SOMA_1216_PC_TECLADO -->

Va encima del 1215. El plan está en [SOMA_PC.md](SOMA_PC.md).

MS-DOS 6.22 arrancó en el equipo del autor desde su disquete, pero su instalador no hacía caso al teclado (27-12). Con FreeDOS iba bien.

## Qué cambia

- **El teclado contesta a tiempo.** Cuando un programa pregunta qué teclado hay, la respuesta llegaba al acabar el tramo de la máquina, hasta 16 ms después. Quien espera menos se queda con un dato equivocado, y puede dejar el teclado apagado al volver a escribir el byte de órdenes. Ahora tarda una décima de milisegundo.
- **La BIOS avisa de cada tecla por la INT 15h (AH = 4Fh)**, como decía que hacía: los programas pueden cambiarla o quedársela.
- El byte de órdenes del controlador es el de un AT (45h), el estado dice si lo último fue una orden, y la BIOS apunta cuándo contesta el teclado (luces).
- La rutina del teclado está donde la tenía el AT (F000:E987).
- **`abrir somapc informe`**, en la Terminal: por dónde va la máquina (registros, interrupciones, teclado y si la ventana está delante). Sirve para buscar fallos con una foto.

## Comprobado

- `tests/test_pc_tecl_1216.c`, en `make test`: un programa que hace con el teclado lo que un instalador: pregunta cuál es con poca paciencia, cambia el byte de órdenes, enciende las luces y mira las teclas por la INT 15h y por una INT 9 propia. Antes fallaba en la primera pregunta.
- Con FreeDOS en SOMA entero con QEMU, con teclado PS/2 y con teclado USB.
- **Sin comprobar**: que esto fuera lo que le pasaba al instalador de MS-DOS 6.22. No se tiene aquí; lo dirá el autor.

## Archivos protegidos

No toca ninguno.
