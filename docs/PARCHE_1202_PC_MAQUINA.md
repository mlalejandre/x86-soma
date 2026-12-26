# Parche 1202: la máquina y la BIOS de SOMA PC

<!-- SOMA_1202_PC_MAQUINA -->

Va encima del 1201. El plan está en [SOMA_PC.md](SOMA_PC.md). Tampoco se ve todavía en SOMA: la ventana es el 1203.

## Qué hace

- **La máquina** (`src/apps/pc_maq.c`): hasta 1 MB y memoria extendida, los dos 8259, el 8253, el 8042 con el teclado (juego 1) y la línea
  A20, el reloj de la CMOS y la pantalla de texto de 80x25 y 40x25 con cursor, parpadeo y paleta, en 720x400.
- **La BIOS** (`src/apps/pc_bios.c`), escrita de cero: arranque con cuenta de memoria, INT 10h (texto), 11h, 12h, 13h (disquetes de 160 KB a
  2,88 MB y discos duros, con las extensiones de EDD), 15h, 16h (también las de 101 teclas, Alt con códigos y Ctrl+Inter), 1Ah y 19h.
- **Sin disco**, lo dice y espera: se mete el disquete, se pulsa una tecla y arranca.
- **En reposo no gasta**: con DOS esperando en la línea de órdenes, la CPU está en HLT y el tiempo salta de tic en tic. Los programas que
  preguntan sin parar por una tecla también descansan.

## Comprobado

- `tests/test_pc_maq_1202.c`: arranca de un disquete de prueba propio (`tests/asm/pc_prog_1202.asm`) que usa memoria, equipo, geometría, reloj, teclado,
  lectura y escritura; los sectores llegan tarde a propósito, como en el proceso aislado; Ctrl+Alt+Supr; la hora y la imagen.
- **FreeDOS** (núcleo 2043 y FreeCOM 0.86) arranca en el perfil Classic, y `dir`, `copy`, `type`, `echo >`, `date` y `set` funcionan; un archivo copiado dentro
  sale idéntico. No va en el repositorio: se pasa con `PC_DOS=imagen.img`.
- **MS-DOS 6.22 no se ha probado**: hacen falta los disquetes del autor.

## Lo que falta

El altavoz, los modos gráficos, el ratón y la DMA (fase 2). El controlador de disquete no existe como chip: solo por INT 13h, que es lo que usa DOS; no
arrancarán los juegos con disquete propio ni los programas de copia que le hablan directamente.
