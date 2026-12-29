# Parche 1307: los fondos de cristal, solo donde cambia

<!-- SOMA_1307_CRISTAL -->

Va encima del 1306. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

Un `backdrop-filter` (menús, cabeceras y diálogos de cristal) desenfoca lo que tiene debajo. Al cambiar algo encima, debajo o cerca se rehacía entero: con un diálogo que cubre la
ventana, cambiar una cifra costaba desenfocar la ventana entera en cada cuadro. Y con más de ocho cristales en la página se repintaba todo siempre.

## Qué cambia

- **Solo hasta donde llega** (`cristales` y `trozo_cristal`, `web_vivos.inc`): el trozo que cambia crece lo que alcanza el desenfoque, y se pinta aparte con otro tanto de margen, porque en la
  ventana ya está lo de encima del cristal y de ahí no se puede leer.
- **Un trozo da los mismos puntos que el total** (`fondo_lee`, `web_efecto.inc`): los desenfoques grandes trabajan por bloques, y ahora empiezan siempre en el mismo sitio de la caja.
- **Hasta 32 cristales** por página (antes, 8), y también cuando el trozo cae donde da la vuelta el anillo del desplazamiento.

## Medido

Un contador dentro de un diálogo sobre fondo desenfocado: de 25-32 ms por cuadro a 3,5-5,6.

## Comprobado

- `tests/web/1307/cristal.html`: 14 cristales de siete clases, unos encima de otros, y 60 cajas que cambian al azar; 24 semillas a dos alturas con `BANCO_VENTANA=3`, mal 0.
- `test_motor_web_959 --solo=1307`; tres averías puestas a propósito, detectadas. ASan y UBSan, sin avisos.

## Archivos protegidos

Ninguno.
