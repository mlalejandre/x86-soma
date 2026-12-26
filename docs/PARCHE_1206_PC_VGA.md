# Parche 1206: SOMA PC, los gráficos (CGA, EGA, VGA) y el ratón

<!-- SOMA_1206_PC_VGA -->

Va encima del 1205. El plan está en [SOMA_PC.md](SOMA_PC.md). Abre la fase 2.

## Qué hace

- **Los modos gráficos de una VGA**, en todos los perfiles: 04h a 06h (CGA), 0Dh a 10h (EGA), 11h a 13h (VGA), texto de 25, 28 y 50 líneas y de 40 columnas, y los que se montan los juegos cambiando registros:
  Mode X, páginas, desplazamiento fino, pantalla partida.
- **El ratón de SOMA es el de DOS**, sin capturarlo ni soltarlo: los programas lo ven justo donde está el puntero. El controlador (INT 33h) está en la BIOS, no hay que cargar nada. Mientras un programa usa
  el ratón, el puntero de SOMA se quita de encima de esa pantalla para no ver dos. Si se carga otro controlador (`MOUSE.COM`), manda ese.
- Los juegos de CGA que cambian los colores por su cuenta (3D8h y 3D9h) salen con los suyos.

## Cómo funciona

- `src/apps/pc_vga.c`: 256 KB en cuatro planos, los cuatro modos de escritura y los dos de lectura. La imagen sale de los registros, no del número del modo. El modo 13h va como memoria normal, sin pasar por la tarjeta.
- La imagen se recoge **justo cuando el monitor acabaría de pintarla**: los juegos que borran y dibujan en el retrazo no parpadean.
- `src/apps/pc_raton.c`: el controlador y su aviso (IRQ 12, o la 4 en el XT). La flecha se pinta encima de la imagen; en la memoria del programa no se toca nada.
- Las letras del modo texto viven donde en una VGA (el plano 2), y un programa puede cambiarlas: la página 850 de MS-DOS en español, los marcos de Norton.
- La letra de 8x8 es del dominio público (font8x8, a partir de la de IBM); la de 8x14 y 8x16 es la Spleen que ya estaba.

## Comprobado

- `tools/pc_prueba_vga.py`: el mismo programa arranca en SOMA PC y en QEMU, y se comparan las dos pantallas. **Doce escenas salen idénticas punto por punto** y otra solo cambia en las letras (la nuestra es otra).
  Las otras dos de texto cambian en la letra y en el parpadeo, que QEMU no hace.
- Lo que QEMU 8 no hace (el desplazamiento de a puntos y la máscara de la paleta) se comprueba aparte, con lo que dice la documentación de IBM.
- `tests/test_pc_vga_1206.c`, en `make test`: las quince pantallas, el retrazo y el ratón (posición, topes, botones, la rutina del programa y su IRQ).
- Con FreeDOS: CGA Compatibility Tester (menús, las seis paletas, carta de ajuste) y un programa de dibujo con ratón; este último, también en SOMA entero con QEMU (`tests/prueba_somapc_vga_1206.py`).
- **Sin probar**: juegos comerciales, MS-DOS 6.22 y el T480s.

## Lo que falta

- El sonido (1207).
- El modo de 80x100 de la CGA y los que cambian de registros a mitad de pantalla.

## Archivos protegidos

No toca ninguno.
