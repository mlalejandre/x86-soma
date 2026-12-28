# Parche 1273: Reiniciar SOMA PC desde dentro

<!-- SOMA_1273_REINICIO -->

Va encima del 1272. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

Salió instalando FreeDOS en el PC Classic (8086). El instalador pide reiniciar, y al volver el PC se quedaba parado cargando el disquete.

- **Los programas de DOS que reinician a la manera clásica ya reinician de verdad.** Saltan a la dirección FFFF:0000. SOMA PC volvía a buscar el disco de arranque, pero dejaba puesto lo del DOS anterior, y el nuevo se cargaba encima. En los demás PC solía pasar desapercibido, porque reinician de otra forma.
- **Reiniciar ya no puede dejar SOMA PC sin responder.** Tras un reinicio desde dentro, el PC corría de golpe tanto tiempo como llevara encendido. Con un disco de arranque se cortaba enseguida. Sin él, y tras horas encendido, podía tardar mucho.

## Cómo está hecho

- `post` (`src/apps/pc_bios.c`): si el PC ya había arrancado, es un reinicio, y pasa por el mismo camino que el botón.
- `pcm_corre` (`src/apps/pc_maq.c`): tras reiniciar corre solo lo que quedaba.

## Comprobado

- `test_pc_reinicio_1273`: en los seis PC, en frío y en caliente.
- FreeDOS 1.4, edición de disquetes: instalado entero en el 286 (con sus ocho disquetes de 1,2 MB), y ahí arranca del disco duro con ratón, CD y carpeta compartida. En el PC Classic, con los de 720 KB, reinicia y sigue instalando.

## Archivos protegidos

No toca ninguno.
