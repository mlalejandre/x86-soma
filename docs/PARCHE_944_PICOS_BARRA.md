# Parche 944: los «piquitos» de la barra siempre en su sitio

<!-- SOMA_944_PICOS_BARRA -->

Lo vio el autor: las curvas de abajo del botón de SOMA (a la izquierda) y de la barra del reloj (a la derecha) unas veces estaban
y otras no. Son las curvas que unen el lado de fuera de esas dos solapas con el borde de la pantalla (921).

## La causa

Esas dos curvas quedan **debajo** de la franja de la barra (de `y = alto de la barra` a 14 px más abajo). Para no dibujar la barra
entera en cada fotograma, el escritorio guarda una copia de la franja y la vuelve a poner mientras no cambie nada (480). La copia
es solo la franja: no lleva las curvas.

- Cuando se pintaba el fondo debajo (al arrancar, al volver al escritorio, al recomponer una zona que llega a la esquina), salía
  la barra guardada y los piquitos se quedaban fuera.
- Cuando la barra se dibujaba entera (cambia la hora, el estado de SOMA, el ratón encima), volvían.

En QEMU se ve justo después de arrancar: sin piquitos; con el arreglo, están.

## Qué cambia

- `hz_solapa_picos` pinta esas dos curvas, con los mismos números que `hz_solapa` (lo que asoma la solapa, el tamaño de la curva
  y el lado). La barra guardada las pinta siempre después de ponerse.
- Sin ventanas, lo de debajo es el fondo del escritorio: se repone antes de pintar la curva. Así el borde suavizado no se va
  oscureciendo por pintarlo una vez y otra encima de sí mismo. Con ventanas no se toca lo de debajo, y la barra entera ya las
  pinta con `hz_solapa`.

## Pruebas

- `tests/test_picos_barra_944.py` (8 comprobaciones):
  - la curva es la misma que la de `hz_solapa`, y la prueba avisa si una cambia sin la otra;
  - la barra guardada la pinta antes de volver;
  - lo de debajo solo se repone sobre el fondo.
- Capturas en QEMU antes y después del arreglo (esquinas de arriba a 4 aumentos).
- Banco del escritorio (`escritorio zona comprueba`, `escritorio cuerpo comprueba` y `megadrive parcial comprueba`, con y sin
  opacidad 85; y `--compara`): 0 puntos distintos. La única excepción es `megadrive parcial` con opacidad 85, que ya fallaba igual
  antes.
