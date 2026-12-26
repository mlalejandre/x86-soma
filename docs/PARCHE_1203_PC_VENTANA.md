# Parche 1203: la ventana SOMA PC

<!-- SOMA_1203_PC_VENTANA -->

Va encima del 1202. El plan está en [SOMA_PC.md](SOMA_PC.md). Con este parche SOMA PC ya se usa.

## Qué hace

En Inicio (y buscando «dos», «ordenador antiguo» o «disquete») hay una aplicación nueva, **SOMA PC**:

- **Encender, Apagar y Reiniciar**, y tres velocidades: 4,77 MHz, 16 MHz y Turbo.
- **A: y B:**, disquetes, y **C:**, disco duro: se pulsan para elegir una imagen (`.img`, `.ima`, `.vfd`, `.dsk`, `.flp`). «Sacar» los quita. Se pueden cambiar
  con la máquina encendida, como hace falta para instalar MS-DOS 6.22, que son tres disquetes.
- **El teclado es del PC** mientras está encendido y delante: también Esc, F1 y las teclas que mantienes apretadas. Con otra ventana, el panel o un cuadro delante, no le
  llega nada, y las que quedaran apretadas se sueltan.
- Los discos y la velocidad se recuerdan (`/etc/somapc.conf`).
- En la Terminal: `abrir somapc`, y detrás `enciende`, `apaga`, `reinicia`, `disco a RUTA`, `disco a fuera`, `velocidad 1-3`, `teclea dir~` (`~` es Intro), `texto` (lo que pone la
  pantalla) y `estado`.

## Cómo funciona

- La máquina corre en `pcsvc`, un proceso de ring 3 que solo puede dormir y esperar. La ventana le habla por una región compartida (`src/core/pc_abi.h`). Cuando necesita un sector lo pide; la
  ventana comprueba que cae dentro de la imagen elegida y lo lee o lo escribe. No puede tocar ningún otro archivo.
- Si un programa rompe el emulador, se apaga la máquina y se dice; SOMA sigue.
- Un hilo (`somapc`) marca el ritmo cada 16 ms. La pantalla solo se rehace si ha cambiado: con DOS esperando, late el cursor y nada más.
- En AArch64 no hay procesos de ring 3: la máquina corre en el núcleo, como las consolas.
- Se escribe en las imágenes que están en Mi unidad y en los USB con exFAT. En los USB con FAT son de solo lectura, y DOS dice que el disquete está protegido.

## Comprobado

- `tests/test_pc_app_1203.c`: la ventana con la máquina de verdad debajo.
- `tests/prueba_somapc_1203.py` (QEMU): SOMA PC dentro de SOMA, con un disquete en un pendrive; con `PC_DOS=imagen.img`, FreeDOS arranca y contesta a `dir`.
- **Sin probar en el T480s**, ni con MS-DOS 6.22, ni escribiendo en una imagen de Mi unidad en QEMU (la escritura se ha probado en el anfitrión).

## Archivos protegidos

No toca ninguno. Por eso las órdenes van en `abrir somapc` y no en una orden `somapc` propia: la tabla de órdenes está en `shell.c`, que es protegido. Si el autor da permiso, es una línea.
