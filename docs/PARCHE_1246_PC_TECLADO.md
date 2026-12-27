# Parche 1246: el ratón ya no puede dejar mudo al teclado de SOMA PC

<!-- SOMA_1246_PC_TECLADO -->

Va encima del 1245. El plan está en [SOMA_PC.md](SOMA_PC.md).

El autor no podía teclear en SOMA PC (27-12, 17:47).

## Qué pasaba

En un PC el teclado y el ratón PS/2 comparten un solo hueco para dejar sus datos. Si el ratón se quedaba encendido y nadie leía lo suyo, su dato tapaba el hueco para siempre y **el teclado dejaba de ir en todos los ordenadores desde el 286**, hasta reiniciar. Windows enciende el ratón, así que puede quedar así al fallar su arranque o al salir a DOS.

## Qué cambia

- Si hay teclas esperando y el dato del ratón lleva 20 milisegundos sin que lo lean, se tira.
- Si se pierde el aviso de una tecla, se repite. Y si un programa enciende los avisos con una tecla ya esperando, le llega, como en un 8042 de verdad.

## Comprobado

- `tests/test_pc_tecl_1246.c`, en `make test`: los seis ordenadores en cinco situaciones (ratón quieto, con controlador, encendido sin nadie que lo lea, sin aviso, y con el aviso de una tecla perdido). Antes fallaba en diez de las treinta.
- `tests/prueba_somapc_teclado_1246.py`, en SOMA entero con QEMU y cuatro núcleos: los seis ordenadores con DOS, **con las teclas y el ratón apretados de verdad** y no con la orden `teclea`, que se salta la ventana; en el 386 tras cambiar de ventana y en el 486 a pantalla completa. También con teclado USB y ocho núcleos.
- Con el teclado español de FreeDOS (`KEYB SP`), en los seis y a tres velocidades cada uno.
- **Sin comprobar**: que esto sea justo lo que le pasó al autor. No se ha podido repetir con su disco. Si sigue igual, hace falta `abrir somapc informe`.

## Archivos protegidos

No toca ninguno.
