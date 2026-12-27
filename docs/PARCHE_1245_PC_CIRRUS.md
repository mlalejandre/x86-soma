# Parche 1245: SOMA PC tiene una gráfica que Windows conoce, y Windows va más rápido

<!-- SOMA_1245_PC_CIRRUS -->

Va encima del 1244. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- **SOMA PC lleva una tarjeta gráfica que Windows conoce**: una Cirrus Logic, la GD5446 (bus PCI) en el 486 y los Pentium y la GD5428 (ISA) en el 386. La VGA y los modos VESA de antes siguen igual: la Cirrus son registros que se añaden.
- **La Sound Blaster 16 contesta a lo que preguntan los controladores de Windows**: la identificación por DMA (orden E2h) y el puerto MIDI, MPU-401, en 330h.
- **Windows va más rápido y el freno ya no se pasa.** Un Pentium a 200 MHz podía quedarse en 24 dentro de Windows 95. Eran dos cosas: dibujar en 16 colores costaba hasta diez veces más que cualquier otra instrucción, y la velocidad bajaba de golpe y tardaba unos diez segundos en volver.

## Qué hay en cada ordenador

| | 386 | 486 | Pentium | Pentium MMX |
|---|---|---|---|---|
| Memoria | 4 MB | 16 MB | 32 MB | 64 MB |
| Gráfica | Cirrus GD5428, 1 MB | Cirrus GD5446, 2 MB | GD5446, 4 MB, y Voodoo | GD5446, 4 MB, y Voodoo |
| Sonido | Sound Blaster Pro 2 | Sound Blaster 16 | Sound Blaster 16 | Sound Blaster 16 |
| CD-ROM | MSCDEX en DOS y ATAPI en 170h, IRQ 15 | igual | igual | igual |
| Discos | IDE en 1F0h, IRQ 14 | igual | igual | igual |
| Ratón | PS/2 e INT 33h | igual | igual | igual |

La Sound Blaster está en 220h, IRQ 5, DMA 1 (y 5 en la 16); la AdLib, en 388h.

## En Windows

- **Windows 95 ya instalado**: Panel de control, «Agregar nuevo hardware», y que lo busque él. Tiene que encontrar el bus PCI, la «Cirrus Logic 5446 PCI» y la Sound Blaster 16; pedirá el CD. En el 386, la 542x. Si se instala de cero, las busca durante la instalación.
- **Windows 3.1 y 3.11**: en la instalación, Super VGA de 256 colores. El sonido, en Controladores, «Creative Labs Sound Blaster».
- **Si se instala Windows 95 encima de Windows 3.11** y al arrancar falta un archivo como `vpmtd.386`: es una línea del antiguo. En `SYSTEM.INI`, sección `[386Enh]`, un punto y coma delante de esa línea `device=`.

## Cómo está hecho

- `src/apps/pc_cirrus.c`, dentro de la máquina aislada: la memoria seguida, las ventanas de A0000h, el motor de copias con sus dieciséis operaciones (de pantalla a pantalla y desde el procesador, dibujos de 8 x 8, letras y rellenos), el puntero por hardware, los registros en memoria, sus modos de BIOS y su sitio en el bus PCI, que ahora también lo hay en el 486.
- `src/apps/pc_vga.c`: los modos de 16 colores leen y escriben los cuatro planos de una vez. Cada byte cuesta además unos 60 nanosegundos del reloj del PC, porque en uno de verdad el procesador espera a la tarjeta.
- `src/apps/pc_cpu.c`: al cambiar de tablas de páginas solo se vacían los huecos de la TLB que se han usado, e INVLPG ya no la vacía entera.
- `src/apps/pc_app.c`: el freno mira cuatro veces por segundo, baja como mucho a la mitad de una vez y sube en cuanto sobra tiempo.

## Comprobado

- `tools/pc_prueba_cirrus.py`, contra la Cirrus de QEMU: 16 escenas de 8, 16 y 24 bits por punto con 400 copias al azar cada una, por los puertos y por memoria, más el puntero: **iguales punto por punto**. En dos detalles se hace distinto a propósito: la fila por la que empieza un dibujo y el primer punto de los dibujos de 24 bits recortados, que QEMU no respeta.
- `tests/test_pc_cirrus_1245.c`, en `make test`: esas escenas, 180.000 accesos con valores al azar sin salirse de la memoria, 40.000 accesos a la VGA contra la cuenta plano a plano, la TLB, el bus PCI y la Sound Blaster.
- La VGA y la SVGA, iguales que antes (`tools/pc_prueba_vga.py`).
- Medido en el equipo de pruebas, en millones de instrucciones por segundo del PC: rellenar en 16 colores, de 20 a 567; copiar, de 65 a 367; lo demás, igual o algo mejor (unos 200).
- **Sin probar**: Windows, porque aquí no lo hay, y el T480s. Los nombres con los que Windows encuentra cada tarjeta son los que da con esas mismas tarjetas de verdad.

## Qué falta

- La música MIDI de Windows suena por la AdLib (OPL3): no hay sintetizador detrás del MPU-401.
- Grabar con la Sound Blaster da silencio, y no hay joystick.
- Un equipo que no llegue a 200 MHz seguirá bajando, pero solo a lo que le falte.

## Archivos protegidos

No toca ninguno.
