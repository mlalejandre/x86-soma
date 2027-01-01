# Parche 1618: jugar sin girar en vacío

<!-- SOMA_1618_SIN_GIRAR -->

Va encima del 1617.

## Qué pasaba

Mientras se juega, SOMA empieza cada cuadro cuando el panel pasa por una línea concreta (905). Para clavarla, el último tramo de la espera lo hace dando vueltas: de 1,5 a 2,5 ms por cuadro, un 12 % de un núcleo.

Esa precisión hacía falta para copiar la imagen por delante del panel. Si el cambio lo hace la gráfica en el refresco ([1614](PARCHE_1614_INTEL_CAMBIO.md), [1617](PARCHE_1617_INTEL_PLANO.md)), no.

## Qué cambia

Con el cambio de búfer de tres memorias o el plano en uso:

- El hilo duerme hasta el final en vez de girar.
- Cada cuadro empieza al comenzar el refresco, no en la línea donde empieza la imagen. Así hay un cuadro entero del panel para emular.

Sin ellos, todo sigue como estaba.

## Pruebas

`tests/test_atar_905.c`, con el panel del T480s simulado y 1200 cuadros de 2 a 14 ms de trabajo: de 2,0 ms girando por cuadro a 0, y ni un cuadro repetido o perdido.

Falta medirlo en el T480s, con `megadrive medir`.
