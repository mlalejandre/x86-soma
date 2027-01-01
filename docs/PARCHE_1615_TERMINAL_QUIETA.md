# Parche 1615: la Terminal y Dibujar, quietas con el ratón encima

<!-- SOMA_1615_TERMINAL_QUIETA -->

Va encima del 1614 y completa el [1613](PARCHE_1613_RATON_QUIETO.md).

## Qué pasaba

La Terminal se daba por cambiada dos veces en cada movimiento del ratón: una al moverlo y otra porque el escritorio llama a «botón suelto» en cada movimiento, no solo al soltarlo. Dibujar tenía lo segundo. El escritorio entero se recomponía unas 27 veces por segundo.

## Qué cambia

- La Terminal mira qué queda resaltado bajo el puntero (los cinco botones, la barra de desplazamiento, el menú y los símbolos) y solo se repinta si eso cambia, o si se está arrastrando.
- Dibujar se repinta si hay un botón pulsado, un trazo en marcha o cambia el punto del lienzo que dice la barra de estado.

Medido en QEMU con un ratón de verdad moviéndose dentro de la Terminal, con otras dos ventanas detrás:

| Núcleo 0 ocupado por el escritorio | Antes | Ahora |
|---|---|---|
| Ventanas opacas | 15,3 % | 5,9 % |
| Ventanas al 85 % | 29,3 % | 7,5 % |

Con el 1613, las demás aplicaciones quedan entre el 7 y el 10 % (antes, entre el 19 y el 25). En Dibujar, con el puntero sobre el lienzo, sigue en el 21 %: las coordenadas cambian en cada movimiento.

## Pruebas

- `tests/test_raton_quieto_1613.py` mira también estas dos.
- `tests/prueba_terminal_quieta_1615.py`, en QEMU, con un ratón de verdad.
- La ventana de la Terminal, comparada con la versión anterior en 52 posiciones del puntero: igual punto a punto.
