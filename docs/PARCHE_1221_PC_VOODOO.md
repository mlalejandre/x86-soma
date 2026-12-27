# Parche 1221: una Voodoo Graphics en el Pentium de SOMA PC

<!-- SOMA_1221_PC_VOODOO -->

Va encima del 1220. El plan está en [SOMA_PC.md](SOMA_PC.md).

Lo pidió el autor el 27-12: «la mítica Sound Blaster o la tarjeta gráfica Voodoo». La Sound Blaster está desde el 1207 y el 1215.

## Qué hace

- El **Pentium** y el **Pentium MMX** llevan una aceleradora 3D como la 3dfx Voodoo Graphics de 1996, con 2 MB de imagen y 2 MB de texturas.
- Como en la de verdad, la VGA pasa a su través: cuando un juego la enciende, en la pantalla sale ella; al acabar, vuelve la VGA.
- **Para probarla sin buscar un juego**: `C:\SOMA\VUDU` en DOS. Es una demostración propia: un microchip que gira sobre un suelo con niebla. Con una tecla se sale, y dice los cuadros por segundo. SOMA la deja en el disco C: al encender. Hay que arrancar sin EMM386.
- Los juegos de DOS para 3dfx traen lo suyo (`GLIDE2X.OVL` o la versión «3dfx» del juego) y no hay que instalar nada.

## Cómo está hecho

- `src/apps/pc_vudu.[ch]`: la tarjeta entera, con enteros. Registros en memoria, triángulos con corrección de menos de un punto, texturas de los formatos de la SST-1 (paleta, YIQ, 565, 1555, 4444...), niveles, filtro bilineal, perspectiva, mezcla, alfa, niebla, profundidad en Z o en W, croma, punteado, tramado y escritura directa en la imagen. Escrita a partir de la especificación pública de 3dfx.
- **El bus PCI**: puertos CF8h y CFCh y la BIOS (INT 1Ah, AH=B1h), con el puente, el de ISA y la Voodoo.
- `pc_cpu.c`: los registros en memoria reciben enteros los accesos de 2 y 4 bytes, y lo que no es memoria directa guarda su traducción de página. La VGA también lo aprovecha.
- `tests/asm/pc_vudu_1221.[asm,c,py]`: la demostración. Sus 4,5 KB van en `src/apps/pc_vudu_com.h`.

## Rapidez

En el equipo donde se ha hecho, más lento que el T480s, un hilo da 49 millones de puntos por segundo con textura filtrada y 27 con mezcla y niebla. La tarjeta de verdad daba 45. El procesador emulado y ella comparten ese hilo.

## Qué falta

- Una segunda unidad de texturas, la Voodoo 2 y el modo de dos tarjetas (SLI).
- El tramado se suma, pero no se resta al mezclar (bit 19 de fbzMode): algo más de grano en las transparencias.
- La BIOS de PCI de 32 bits (BIOS32).

## Comprobado

- `tests/test_pc_vudu_1221.c`, en `make test`: 400 triángulos al azar punto por punto, que dos vecinos no dejen huecos ni repitan puntos, texturas, niveles, paletas, perspectiva, profundidad, mezcla, alfa, niebla y escritura directa, todo contra la cuenta hecha con decimales; y 100.000 escrituras al azar.
- La demostración, en FreeDOS, en el motor suelto y en SOMA entero con QEMU (`tests/prueba_somapc_vudu_1221.py`), con captura.
- El procesador, tras el cambio: test386 igual, y las mismas capturas de un 386 de verdad que antes.
- **Sin probar: ningún juego ni la biblioteca Glide de 3dfx.** No hay otra Voodoo con la que compararla aquí, así que es lo más probable que necesite arreglos cuando el autor pruebe el primer juego.

## Archivos protegidos

No toca ninguno.
