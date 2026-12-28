# SOMA PC: el plan y cómo está hecho

**Dónde estamos y cómo seguir: [SOMA_PC_SIGUE.md](SOMA_PC_SIGUE.md).** <!-- SOMA_1295_TRASPASO -->

<!-- SOMA_1201_PC_CPU -->

SOMA PC es un ordenador compatible con el PC de los 80 y los 90 dentro de SOMA: arranca MS-DOS 6.22 desde un disquete o desde su
propio disco duro. **Un solo núcleo, seis perfiles** (una tabla en `src/apps/pc_maq.c`), no cuatro emuladores:

| Perfil | Procesador | Memoria | Vídeo | Sonido | Llega en |
|---|---|---|---|---|---|
| SOMA PC Classic | 8086/186 | 640 KB | texto, CGA, EGA | altavoz | fases 1 y 2 |
| SOMA PC AT | 286 | 2 MB | VGA | Sound Blaster 2.0 | parche 1217 |
| SOMA PC VGA | 386 | 4 MB | SVGA, Cirrus GD5428 | Sound Blaster Pro | fases 2 y 3 |
| SOMA PC Gold (el principal) | 486 DX2 a 66 | 16 MB | SVGA, Cirrus GD5446 | Sound Blaster 16 | fase 4 |
| SOMA PC Turbo | Pentium a 133 | 32 MB | SVGA, Cirrus GD5446 | Sound Blaster 16 | fase 5 |
| SOMA PC MMX | Pentium MMX a 200 | 64 MB | SVGA, Cirrus GD5446 | Sound Blaster 16 | parche 1217 |

**El objetivo no es un juego concreto** (aclarado por el autor el 26-12): poder con todo lo que corría en MS-DOS y en un 386, un 486 y un Pentium. Por eso cada pieza se compara entera con
la de verdad (procesador, coprocesador, VGA, AdLib), no con lo que use un programa. Muestras para saber que va bien: **Monkey Island** (fase 2), **Doom II** (fase 3) y **PC Fútbol 5.0** (fase 4).

## Decisiones (acordadas con el autor el 26-12-2026)

- **Procesador nuevo** (`pc_cpu.c`), no el V30MZ adaptado: aquel es de 16 bits, solo de modo real y va byte a byte.
- **Ventana propia «SOMA PC»**, como el ordenador de entonces: se enciende, se mete un disquete, se escribe en DOS.
- **Proceso propio de ring 3** (`src/user/pcsvc.c`), no `emusvc`: no ve archivos, ni red, ni pantalla. Los sectores se los pide a la
  ventana. En AArch64, dentro del núcleo como las demás consolas; por eso **todo con enteros** (también el x87 y el OPL).
- **BIOS propia.** De DOSBox, DOSBox-X, 86Box, Bochs, Fake86 y FreeDOS se estudia el comportamiento; no se copia código: son GPL o
  LGPL y SOMA es MIT.
- **El tiempo de la máquina son sus instrucciones** (`ipms`, instrucciones por milisegundo): a la misma entrada, siempre lo mismo.
- **MS-DOS y los juegos los pone el autor.** No van en el repositorio. Aquí se prueba con FreeDOS y con programas propios.
- **El disco de SOMA PC se usa también desde SOMA** (pedido el 26-12), con dos piezas:
  - **C:**, su disco duro, un archivo `.img` con FAT16 en Mi unidad. **Con la máquina apagada**, SOMA lo abre como una carpeta más
    (Archivos, Terminal, cuadro de abrir), para leer y escribir. Con la máquina encendida, solo leer: DOS guarda la FAT en memoria y
    escribir por debajo la rompería.
  - **Una unidad de intercambio** (`S:`): una carpeta normal de Mi unidad que DOS ve **en vivo** por el redirector de red
    (INT 2Fh, AH=11h; lo mismo que usan los CD-ROM y las redes de DOS), con las dos partes escribiendo a la vez sin peligro.

## Números de parche

La serie de SOMA PC empieza en el **1201**. Se hizo a la vez que la del navegador (1131 a 1136), en otra conversación, y por eso no hay
parches del 1137 al 1200. Desde el 1211 hay una sola línea. Del 1222 en adelante, el número siguiente está en [SOMA_MAC.md](SOMA_MAC.md). Lo de SOMA PC va en archivos propios (`src/apps/pc_*`,
`src/user/pcsvc.c`, `src/core/pc_*abi.h`, `tests/*pc_*`) más las líneas que dan de alta la ventana en `src/ui`.

## Fases

**Fase 1, SOMA PC-XT: arrancar MS-DOS.**

- [x] 1201 procesador: 8086, 186, 286 y 386 en modo real, con registros y prefijos de 32 bits, comprobado contra un 386 real.
- [x] 1202 máquina: 8259, 8253, 8042, CMOS, texto de 80x25, BIOS propia, disquetes y discos duros por INT 13h.
- [x] 1203 proceso aislado y ventana «SOMA PC».
- [x] 1204 disco C: propio, ya con formato, y a la vista en Archivos y la Terminal (`/usb/SOMA_PC`): se escribe con la máquina apagada y se lee siempre.
- [x] 1205 unidad de intercambio S: en vivo (`SOMA PC/Compartida` de Mi unidad).
- [x] 1216 el teclado contesta a tiempo y avisa por la INT 15h (lo pidió el instalador de MS-DOS 6.22).
- [x] MS-DOS 6.22 instalado y usado por el autor (27-12), en las cuatro máquinas que había.

**Fase 2, SOMA PC-VGA: Monkey Island.** VGA (modo 13h, planares de EGA y VGA, Mode X e Y, paleta), CGA, ratón (INT 33h y PS/2), altavoz,
AdLib (OPL2), DMA y Sound Blaster básica, velocidad regulable, juegos de DOS en la Juegoteca, cada uno con su perfil.

- [x] 1206 CGA, EGA, VGA y Mode X, comparados con la VGA de QEMU, y el ratón (INT 33h) sin capturarlo.
- [x] 1207 altavoz, AdLib, DMA y Sound Blaster 2.0 (`A220 I5 D1 T3`).
- [x] 1210 pantalla completa.
- [x] 1211 lista de juegos de `C:\JUEGOS`, cada uno con su máquina y su velocidad.
- [x] 1218 la ventana como un ordenador: microchips, turbo, marcador de MHz, unidades con luz y arrastrar archivos.
- [ ] los mismos juegos en la Juegoteca, con ficha y carátula.
- [ ] Monkey Island, jugado por el autor.

**Fase 3, SOMA PC-386: Doom y Doom II.** GDT, LDT, IDT, tareas, modo protegido, V86, paginación, extensores (DOS/4GW, DPMI de cada
juego), XMS y EMS con HIMEM y EMM386, sonido digital por DMA.

- [x] 1208 procesador: modo protegido, paginación, tareas y V86; pasa test386 entero.
- [x] 1209 perfil VGA (386, 4 MB) en la ventana y velocidad regulable.
- [ ] HIMEM y EMM386 de MS-DOS 6.22, probados.
- [ ] extensores (DOS/4GW) y Doom.

**Fase 4, SOMA PC-486: PC Fútbol 5.0.** x87 con enteros, SVGA y VESA (640x480 y 800x600), CD-ROM (imágenes ISO y CUE), Sound Blaster 16.


- [x] 1212 coprocesador x87, comparado con el de un Intel de verdad.
- [x] 1213 perfiles 486 (16 MB) y Pentium (32 MB), con CPUID, RDTSC y las demás, reloj CMOS con IRQ 8 y velocidad que se ajusta al equipo.
- [x] 1214 SVGA con VESA 2.0, hasta 1280x1024, comparada con la de QEMU.
- [x] 1215 Sound Blaster Pro (386) y 16 (486 y Pentium), con OPL3.
- [x] 1219 CD-ROM: .iso, .cue y .bin, MSCDEX y música.
- [x] 1220 IDE, ATAPI, disquetes y ratón PS/2 por sus puertos, para Windows.
- [x] 1221 Voodoo Graphics en el Pentium, con su demostración.

**Fase 5, Pentium.** CPUID, RDTSC y las suyas; optimizar midiendo; recompilador solo si las medidas lo piden; Windows 95; MMX.

- [x] 1213 Pentium a 133 MHz con 32 MB.
- [x] 1217 286 a 12 MHz y Pentium MMX a 200 MHz.
- [x] 1245 Cirrus Logic GD5446 y GD5428, y lo que Windows pide a la Sound Blaster 16; los 16 colores, mucho más rápidos.
- [x] 1246 El ratón ya no puede dejar mudo al teclado.
- [x] 1282 a 1292 Windows 3.11 y Windows 95, usados por el autor (28-12), también con 256 colores.
- [x] 1293 y 1294 fichas con esquemas y juegos, y quitar juegos de la lista.

## Cómo está hecho

- `src/apps/pc_cpu.[ch]`, `pc_cpu_op.inc`: el procesador. `pc_cpu_op.inc` se incluye dos veces, con operandos de 16 y de 32 bits.
  Las faltas vuelven con `SALTO_VE` a `pcc_corre` y la instrucción se queda sin hacer: **nada se escribe en un registro antes de
  haber leído y comprobado toda la memoria**; lo que lee y escribe en el mismo sitio usa `leem`. Las banderas van aplazadas
  (`rz`, `rs`, `rp`, `aux`). Toda la memoria pasa por la TLB: la paginación entra en `fisica` (`traduce`).
- `src/apps/pc_cpu_prot.inc`: el modo protegido. Cada segmento lleva en `nr` y `nw` cuánto se puede leer y escribir sin mirar más: quien cambie un segmento lo hace con `pon_seg` o `carga_real`.
- `src/apps/pc_cpu_mmx.inc`: las MMX.
- `src/apps/pc_fpu.[ch]` y `pc_cpu_fpu.inc`: el coprocesador: las cuentas y las instrucciones.
- `src/apps/pc_maq.[ch]`: la máquina. `pcm_corre(us)` corre hasta el próximo suceso (IRQ 0, tecla, alarma). Con la CPU en HLT, el
  tiempo salta: una máquina en reposo no gasta.
- `src/apps/pc_bios.c`: la BIOS. En la ROM solo hay entradas de pocos bytes con `0F 3F n`, que la CPU entrega a `pcb_servicio`. Un
  servicio que espera (una tecla, un sector) devuelve 1 o 2 y la CPU repite la misma instrucción.
- `src/apps/pc_vga.c` (la pantalla sale de los registros, no del número del modo), `pc_svga.c` (SVGA y BIOS VESA), `pc_cirrus.c` (la Cirrus Logic de Windows), `pc_raton.c` (INT 33h dentro de la BIOS), `pc_son.[ch]` (altavoz, Sound Blaster y DMA) y `pc_opl.[ch]` (AdLib): todo lo que
  suena se calcula hasta el momento justo antes de cambiar nada (`pcs_hasta`).
- `src/apps/pc_juegos.[ch]`: la lista de `C:\JUEGOS`. `src/ui/gui_pc_completa.c`: la pantalla completa.
- `src/apps/pc_motor.[ch]`: las órdenes de la ventana sobre la máquina. Lo usan `pcsvc` (x86_64) y la ventana directamente (AArch64 y las pruebas).
- `src/apps/pc_aspecto.[ch]`: el dibujo de los microchips, los botones, el marcador y las unidades. `pc_suelta.[ch]`: lo que se suelta en la ventana, a S:.
- `src/apps/pc_cd.[ch]`: el CD por el lado de DOS (ISO 9660, MSCDEX, música). `pc_cdimg.[ch]`: la imagen, por el lado de SOMA.
- `src/apps/pc_ide.[ch]`: IDE, ATAPI y disquetes por sus puertos. El ratón PS/2, en `pc_raton.c`.
- `src/apps/pc_vudu.[ch]`: la Voodoo y el bus PCI.
- `src/apps/pc_app.[ch]`: la ventana. Con la máquina solo habla el hilo `somapc`; lo demás lo apunta en `g_quiere`.
- `src/apps/pc_fat.[ch]` y `src/apps/pc_unidad.[ch]`: el disco C: visto desde SOMA. Las operaciones de `pc_unidad.c` llegan con el cerrojo de las unidades cogido:
  para leer la imagen, solo `unid_dentro_*`.
- `src/apps/pc_red.[ch]` (DOS), `src/core/pc_red_abi.h` y `src/apps/pc_comparte.[ch]` (SOMA): la unidad S:. En mitad de una orden el proceso puede pedir un archivo (`f_pide`) y
  esperar; la ventana lo atiende dentro de `orden()`.
- `src/apps/pc_letra.h`: la letra de 8x16 en la página 437, de Spleen (BSD de dos cláusulas, `third_party/spleen/LICENSE`).

## Probar

```
make test                                  # test_pc_cpu_1201 y test_pc_maq_1202, entre las demás
python3 tools/pc_prueba_cpu.py             # el procesador contra 1,76 millones de casos de un 386 real (baja 1,2 GB la primera vez)
gcc -O2 -fwrapv tools/pc_prueba_x87i.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o /tmp/x87i && /tmp/x87i 100   # el coprocesador contra el de este equipo; las cuentas, pc_prueba_x87.c
gcc -O2 -fwrapv tools/pc_prueba_486.c src/apps/pc_cpu.c src/apps/pc_fpu.c -o /tmp/p486 && /tmp/p486         # lo del 486 y el Pentium
python3 tools/pc_prueba_vga.py             # la pantalla contra la VGA de QEMU, punto por punto (nasm, qemu-system-i386, Pillow); con `svga`, los modos VESA
PC_DOS=disquete.img python3 tests/prueba_somapc_1203.py CARPETA         # dentro de SOMA, en QEMU, con capturas; igual las demás prueba_somapc_*:
                                           # disco_1204 (C:), s_1205 (S:), vga_1206 (gráficos y ratón), son_1207, 386_1209, completa_1210, juegos_1211, 586_1213, svga_1214, aspecto_1218, cd_1219 y vudu_1221
PC_DOS=disquete.img ./build/tests/test_pc_maq_1202     # además, arranca ese DOS
```

Un disquete de FreeDOS para probar: `KERNEL.SYS` de las versiones de github.com/FDOS/kernel, `COMMAND.COM` de `res/freedos` en
github.com/pbatard/rufus y el sector de arranque de `tests/asm/pc_arranque_1202.asm`:
`mformat -C -f 1440 -i fd.img -B arranque.bin ::` y `mcopy -i fd.img KERNEL.SYS COMMAND.COM ::` (KERNEL.SYS, el primero).

Si algo se para dentro de la máquina, `abrir somapc informe` dice dónde y por qué espera; las demás órdenes, en [SOMA_PC_SIGUE.md](SOMA_PC_SIGUE.md).

## Si la conversación se corta

Pega esto en una nueva:

```
Trabajamos en SOMA: https://github.com/mlalejandre/x86-soma (rama main).
Lee CLAUDE.md del repositorio y sigue su apartado «Empezar una sesión de cero». Después lee docs/SOMA_PC_SIGUE.md: dice por dónde vamos
y qué sigue. No hagas git push: publico yo.
```
