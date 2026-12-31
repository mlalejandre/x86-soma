# Parche 1345: cerrar una pestaña devuelve su memoria al sistema

<!-- SOMA_1345_DEVUELVE -->

Va encima del 1344. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Paso 6 de la línea de trabajo, con un cambio de rumbo que se explica abajo.

## El problema

Todas las pestañas viven en un proceso. Al cerrar una, su memoria quedaba libre **dentro** del proceso, pero este no la devolvía nunca. Con las horas, el navegador ocupaba siempre lo de su peor momento, y esa memoria le faltaba al resto de SOMA.

## Lo que se ha hecho

Cuando hay 24 MB o más libres sin devolver, el proceso da al núcleo la lista de páginas que ya no guardan nada. El núcleo las quita de sus tablas, avisa a los demás núcleos que lo ejecutan y las suelta. Si el navegador las necesita otra vez, se le dan nuevas y a cero.

Un proceso solo puede devolver páginas de su propio montón. Si dijera una que sí usa, quien pierde el dato es él.

## Medido

En SOMA, en QEMU con cuatro núcleos, con otra página trabajando sin parar:

| | Con la pestaña pesada | Al cerrarla, antes | Al cerrarla, ahora |
|---|---|---|---|
| Primera vez | 338 MB | 347 MB | 119 MB |
| Segunda | 352 MB | 360 MB | 121 MB |
| Tercera | 351 MB | 353 MB | 123 MB |

La columna de «antes» es de otra pasada de la misma prueba.

## Por qué no hay un proceso por pestaña

El plan proponía un proceso por pestaña para tres cosas. Dos ya estaban:

- **Una pestaña atascada no bloquea a las demás**: desde el [1327](PARCHE_1327_ATASCOS.md). Si el motor no suelta lo que hace, se lanza otro proceso.
- **Las de fondo ejecutan sus scripts**: desde el [984](PARCHE_984_PESTANAS.md) y el [1332](PARCHE_1332_FONDO.md).
- **Cerrar una devuelve su memoria**: este parche.

Lo que añadiría es que la caída de una página no hiciera recargar las demás. A cambio:

- El motor va en un núcleo propio solo si quedan otros dos libres (871). En un equipo de cuatro núcleos eso da para **dos** procesos; un tercero competiría con el escritorio.
- Las cookies, `localStorage`, `BroadcastChannel` y las ventanas que se abren unas a otras viven dentro del proceso. Habría que mantenerlas iguales entre varios. Un fallo ahí cierra sesiones.

Con dos procesos se protegería a la mitad de las pestañas. **No compensa**, y no se ha hecho. Si algún día se cambia el reparto de núcleos, este es el punto de partida.

## Pruebas

- **`tests/prueba_devuelve_1345.py`**: en QEMU, con dos y con cuatro núcleos. Tres veces: abre una pestaña de más de 200 MB, comprueba que está entera, la cierra y mira cuánto se devuelve. Mientras, otra página mueve sus objetos y al final se cuentan: no falta ninguno.
- Uso al azar en QEMU con webs grabadas (semilla 11): sin caídas.

## Archivos protegidos

`src/user/websvc.c` (la lista de lo que sobra), `src/arch/x86_64/web_r3.c` y `src/core/web_r3_abi.h` (devolverlo). El autor dio permiso el 30 de diciembre de 2026.
