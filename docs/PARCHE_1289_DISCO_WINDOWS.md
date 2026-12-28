# Parche 1289: El disco duro de Windows 95, con su propio controlador

<!-- SOMA_1289_DISCO_WINDOWS -->

Va encima del 1288. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

Windows 95 usaba el disco duro por la BIOS (el «modo de compatibilidad con MS-DOS»), mas lento y mas fragil, en vez de con su controlador. El archivo `C:\WINDOWS\IOS.LOG` del autor decia por que: `ESDI trap handler not called`.

Al arrancar, el controlador de discos de Windows 95 vigila los puertos del disco y le pide un sector a la BIOS. Si la ve tocar esos puertos, sabe que ese disco es el suyo. La BIOS de SOMA PC lee el sector por dentro, sin tocar ninguno, y Windows lo daba
por ajeno. Es el mismo fallo que el del raton del 1288, en otro sitio.

## Que cambia

- La INT 13h del disco duro (leer, escribir, comprobar, buscar, recalibrar y preguntar si esta listo) se hace por los puertos del disco, con instrucciones de verdad, **cuando hay un sistema que los vigila**. Es una rutina nueva en la ROM (F000:8400,
  `tests/asm/pc_hd_1289.asm`), del 386 en adelante.
- Sin nadie que vigile (MS-DOS, tambien con EMM386), todo sigue como antes y va igual de deprisa.
- `abrir somapc informe` guarda tambien `IOS.LOG`.

## Pruebas

`tests/test_pc_disco_win_1289.c`, en cuatro ordenadores y con discos de 16 y 32 cabezas: la BIOS en modo virtual 8086 y un vigilante que atiende cada acceso, como Windows. Ve la orden, y lo leido y lo escrito es lo mismo que sin vigilante, tambien
cruzando de pista y con un cilindro que no existe. El programa recupera todos sus registros.

**Sin comprobar con Windows 95**, que lo pone el autor. Tampoco se sabe si que se pare tras la musica de inicio tiene que ver con esto.

## Archivos protegidos

No toca ninguno.
