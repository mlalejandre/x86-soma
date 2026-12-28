# Parche 1272: El ratón de SOMA PC, aunque cargues MOUSE.COM

<!-- SOMA_1272_RATON_DOS -->

Va encima del 1271. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

SOMA PC trae su propio controlador de ratón: el puntero del DOS está siempre justo donde está el de SOMA. Pero si se cargaba otro (`MOUSE.COM`, o CTMOUSE, que FreeDOS carga solo), mandaba ese. Los dos punteros se separaban, y pulsar un icono daba en el de al lado.

Ahora da igual cargarlo o no. Cuando el programa que lo instala termina, SOMA PC vuelve a poner el suyo. Lo mismo con `MOUSE.SYS` en el CONFIG.SYS. No hay que cambiar ningún archivo.

Los programas que cambian el ratón solo mientras corren no notan nada. Windows tampoco: usa su propio controlador.

## Cómo está hecho

- `deja_raton` (`src/apps/pc_cpu_prot.inc`): mira la INT 33h cuando DOS arranca o termina un programa.

## Comprobado

- `test_pc_raton_dos_1272`: en los seis PC, con las cinco maneras de terminar que tiene DOS.
- FreeDOS 1.4 con CTMOUSE y FreeGEOS (el entorno de ventanas GEOS, hoy libre) a 800 × 600: antes el puntero caía a 60 puntos de donde se señalaba. Ahora, a cero.
- FreeGEOS arranca y se usa en el 386, el 486 y el Pentium MMX: escritorio, carpetas y GeoWrite.
- **Sin comprobar**: el `MOUSE.COM` de Microsoft.

## Archivos protegidos

No toca ninguno.
