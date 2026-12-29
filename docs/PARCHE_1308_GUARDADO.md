# Parche 1308: lo que se anima, guardado pintado

<!-- SOMA_1308_GUARDADO -->

Va encima del 1307. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

Un menú que se despliega, un diálogo que aparece o una tarjeta que crece con `transform` u `opacity` llevan dentro siempre lo mismo, y se volvía a pintar todo, dos veces, en cada cuadro.

## Qué cambia

- **Lo de dentro se guarda pintado** (`web_capas.inc`: `gu_apunta`, `gu_trae`): la pasada de firmas (1132) ya da un número de lo que se pinta dentro de la caja; si es el de la vez anterior, se
  coloca lo guardado. Hasta 24 cajas y 96 MB. Solo vale al pintar justo después de esa pasada (`L->guarda`).
- **Lo que solo crece o se mueve se coloca por filas** (`recta_pinta`), con la mitad de cuentas que lo que gira.
- La opacidad animada (`opacity` con una animación o una transición en marcha) también usa lo guardado.

## Medido

Una página entera que crece y cambia de opacidad a la vez: de 16 ms por cuadro a 8. Doce tarjetas pequeñas, casi todas girando: de 12 a 10; ahí manda girar, no pintar lo de dentro.

## Comprobado

- `tests/web/1308/anima.html`: cajas que giran, crecen, se sesgan y aparecen, con cambios al azar dentro, cosas que giran dentro de otras que giran, y lienzos; 14 semillas a dos alturas con
  `BANCO_VENTANA=3`, mal 0. `test_motor_web_959 --solo=1308`. Con lo guardado confundido a propósito, falla. ASan y UBSan, sin avisos.

## Archivos protegidos

Ninguno.
