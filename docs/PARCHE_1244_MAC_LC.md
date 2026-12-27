# Parche 1244: la familia LC y el IIvx

<!-- SOMA_1244_MAC_LC -->

Va encima del 1243. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

Entran seis Macintosh: LC, LC II, Classic II, Color Classic, LC III y IIvx. Con ellos son dieciocho de Apple. El Classic II, que no tenía ficha, ya la tiene; los otros cinco pasan de
«para más adelante» a encenderse.

| Mac | Procesador | Chip de la placa | ROM | Memoria | Pantalla |
|---|---|---|---|---|---|
| LC | 68020 a 15,7 MHz | V8 | `350EACF0`, 512 KB | 4 MB | 640 x 480 o 512 x 384 |
| LC II | 68030 a 15,7 MHz | V8 | `35C28F5F`, 512 KB | 8 MB | 640 x 480 o 512 x 384 |
| Classic II | 68030 a 15,7 MHz | Eagle | `3193670E`, 512 KB | 8 MB | la suya, 512 x 342, blanco y negro |
| Color Classic | 68030 a 15,7 MHz | Spice | `ECD99DC0`, 1 MB | 8 MB | la suya, 512 x 384 |
| IIvx | 68030 a 31,3 MHz | VASP | `4957EB49`, 1 MB | 8 MB | 640 x 480 o 512 x 384 |
| LC III | 68030 a 25 MHz (anda a 23,5) | Sonora | `ECBBC41C`, 1 MB | 8 MB | 640 x 480, 832 x 624 o 512 x 384 |

Hasta 256 colores; miles, donde el chip los daba. A todos se les supone puesto el coprocesador, que era opcional.

## Cómo

- **La placa** (`mac_lc.c`). En esta familia un solo chip hace de memoria, vídeo, sonido y segundo VIA. Aquí la pantalla no va en una tarjeta de SOMA: es la de la placa, con sus registros.
- **La memoria de los V8.** La soldada va detrás de la añadida, y sus dos primeros megas se ven siempre en `800000h`. La ROM las busca y las ordena escribiendo en un registro.
- **Egret y Cuda** (`mac_egret.c`). El teclado, el ratón, el reloj, los ajustes y el apagado van por un microcontrolador al que se le habla byte a byte por el VIA. No se imita su
  programa, que es de Apple, sino lo que hace visto desde fuera. El Color Classic lleva Cuda, que usa los hilos al revés.
- **Los discos.** Sin tarjeta no hay sitio para el controlador de SOMA, así que se copia encima del de la ROM, en el hueco entre dos de sus entradas. Hasta que el sistema lo abre, el Mac
  lee la ROM de verdad, y su suma sale bien.
- **El sonido** del V8 y del Sonora, que no es el ASC de los Mac II: sin ondas y con otros avisos. El volumen lo lleva otro chip, al que se le habla por Egret.
- Los ajustes de esta familia van en su archivo (`somamac5.pram`), y su monitor se recuerda aparte del de los Mac II.
- `informe` enseña los registros de la placa y los últimos dieciséis mensajes con Egret.

## De dónde sale

Las notas de Apple para cada modelo, los controladores libres de Linux y NetBSD para el orden de los hilos de Egret y Cuda, y MAME (licencia BSD) para los registros medidos en los
aparatos de verdad. De ninguno se ha copiado código.

## Lo que no se ha podido ver

Sin sus ROM aquí, no se ha visto arrancar ningún sistema. Se ha probado con una ROM propia que hace con cada aparato lo que haría la de Apple. El autor tiene la del LC III: es la
primera que hay que probar. Si se para, `abrir somamac informe` dice en qué punto de la conversación con Egret se quedó.

Del Classic II se sabe que su ROM tiene un fallo de Apple que solo da la cara en modo de 32 bits: si no arranca así, ponerlo en 24 bits en el panel Memoria.

## Cómo se prueba

`test_mac_lc_1244` (los seis, con cada monitor: memoria, Egret, Cuda, paleta, avisos, discos, sonido, reiniciar y apagar), `test_mac_app_1224`, `test_fichas_1227` (29 fichas) y, en
QEMU, `prueba_somamac_color_1226.py`. La ROM de prueba la hace `tests/asm/mac_rom_1244.py`.

## Archivos protegidos

No toca ninguno.
