# Parche 1251: el Apple Lisa

<!-- SOMA_1251_LISA -->

Va encima del 1250. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

SOMA MAC tiene ya el **Apple Lisa**, el de 1983: por dentro, un Lisa 2/5 con 2 MB. Con él queda completa la lista de Apple que pidió el autor.

- Lleva una disquetera de 400 KB y un disco duro **ProFile** de 5 o 10 MB, que se crea desde la ventana. El ProFile se crea en blanco: el formato se lo da el instalador del Lisa.
- La ROM (16 KB) la pone el autor en `Mi unidad / SOMA MAC / ROM`. Vale entera o en sus dos mitades de 8 KB (341-0175 y 341-0176), con el nombre que sea.
- Disquetes: imágenes de DiskCopy 4.2 (`.dc42`, `.image`) de 400 KB. Son las buenas, porque llevan las etiquetas de cada bloque, y el sistema del Lisa las usa. Se puede escribir en ellas, y su suma se pone al día. También valen las de 409.600 bytes, sin etiquetas, para lo que no las necesite.
- **F12 es el botón de encendido.** En el Lisa no corta la corriente: avisa al sistema, que guarda todo y se apaga solo.
- La pantalla se ve con su forma: los puntos del Lisa son más altos que anchos.
- Velocidad: 5, 10, 20 o 40 MHz. Los relojes van siempre a su hora.
- Tiene su ficha, con su historia.

## Para empezar

1. Elige el Lisa y, abajo, crea un ProFile de 5 MB.
2. Pon el primer disquete del Lisa Office System 3.1 y enciende. Si no arranca de él, pulsa una tecla durante la comprobación y elige la disquetera en el menú.
3. El instalador pide los demás disquetes según los necesita.

## Cómo está hecho

- `src/apps/lisa_maq.c`: su MMU de segmentos, con cuatro contextos; la pantalla, los dos 6522, el puerto serie, el número de serie, la paridad y el altavoz.
- El chip del teclado, el ratón y el reloj, y el procesador de la disquetera, se imitan por lo que se les pide, no por dentro. Por eso no hacen falta sus ROM.
- El reloj del Lisa acaba en 1995: se le da el año de los suyos que tiene el mismo calendario.
- `src/apps/md_m68k.c`, el 68000 de la Mega Drive y de los Mac de una pieza, sabe ahora de fallos de bus. Son solo para quien los pide (`m68k_con_bus`); en los demás no cambia nada, ni en las partidas guardadas.
- Escrito con el manual del Lisa, el listado de la ROM que publicó Apple, el protocolo del ProFile y las descripciones de la placa de MAME (BSD). No lleva código de nadie.

## Comprobado

- `tests/test_lisa_1251.c`, en `make test`, con una ROM de prueba propia (`tests/asm/lisa_rom_1251.c`): hace a los chips lo mismo que les hace la de Apple. A 5 y a 20 MHz, con las dos clases de imagen de ProFile y con 1.200.000 accesos al azar.
- `test_mac_app_1224` y `test_fichas_1227`: la ROM en dos mitades, crear el ProFile, encender, escribir en los dos discos, expulsar y guardar los ajustes.
- `prueba_somamac_color_1226.py`: lo mismo dentro de SOMA, en QEMU.
- **Sin comprobar**: con la ROM y el sistema de Apple, que aquí no están. Si se queda parado, `abrir somamac informe`.

## Qué no lleva

- La disquetera de 800 KB, las dos disqueteras de 5 pulgadas del primer Lisa, las tarjetas de ampliación ni la pantalla cambiada del Macintosh XL.
- La carpeta compartida: el Lisa no entiende los discos de Mac.

## Archivos protegidos

No toca ninguno.
