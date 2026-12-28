# Parche 1281: Instalar un sistema y poner juegos, sin rodeos

<!-- SOMA_1281_INSTALAR -->

Va encima del 1280. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Segunda ronda de SOMA PC usado como lo usaría cualquiera: instalar un sistema con sus disquetes, compartir una carta y añadir juegos.

## Qué cambia

**Los disquetes, de uno en uno con un clic.** Con el PC en marcha, la caja de A: ofrece el siguiente de la serie: «Poner Disk 2.img». Antes había que abrir el selector, buscarlo y pulsarlo dos veces por cada disquete, y Windows 95 trae más de veinte. Entiende `Disk 1.img`, `DSK09.img` y `Disco 1 de 4.img`. En SOMA MAC sale cuando el Mac expulsa el que tenía.

**Añadir un juego es arrastrarlo.** En la lista de juegos se suelta su carpeta, su `.zip` (también 7z o rar) o su `.exe`, o se pulsa «Añadir un juego». SOMA lo descomprime y lo deja en `C:\JUEGOS`. Antes había que crear la carpeta y copiarlo todo desde Archivos.

**Al salir del juego se vuelve a la lista.** Una tecla y listo; con Control+C uno se queda en DOS. La pausa está para poder leer el error si el juego no arranca.

**Los juegos arrancan también con FreeDOS.** «Jugar» se quedaba en `C:\>`: FreeDOS usa `FDAUTO.BAT` y `FDCONFIG.SYS`, y SOMA solo escribía en `AUTOEXEC.BAT` y `CONFIG.SYS`.

**Además**

- La tecla con la que se apagaba o se volvía del juego quedaba guardada y la recibía el ordenador al encenderlo otra vez.
- «S.COM ya estaba puesto» ya no sale en cada arranque.

## Cómo está hecho

- `mba_siguiente` (`src/apps/maq_barra.h`).
- `pcx_juego` (`src/apps/pc_suelta.c`): copia con el motor de archivos y descomprime con el del Compresor, que analiza el archivo en su proceso aislado.
- `freedos` y `prepara_s` (`src/apps/pc_app.c`); `C:\SOMA\FIN.COM` pide apagar con la INT 15h, AX=53FFh (`src/apps/pc_bios.c`), en todos los modelos.

## Comprobado

- `test_pc_app_1203`, `test_pc_juegos_1211`, `test_pc_apm_1270` y `test_mac_app_1224`, con los casos nuevos.
- A mano en QEMU, con FreeDOS 1.4 en el 386: un Tetris en `.zip` añadido, jugado y de vuelta en la lista; otro juego arrastrado desde Archivos; una carta soltada en la ventana y vista en S:; y los disquetes de FreeDOS puestos uno tras otro.
- **Sin comprobar**: con MS-DOS 6.22 y Windows, que pone el autor.

## Archivos protegidos

No toca ninguno.
