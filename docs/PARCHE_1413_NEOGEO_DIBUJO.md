# Parche 1413: dibujar y animar

<!-- SOMA_1413_NEOGEO_DIBUJO -->

Va encima del 1412. En «Crear juegos», los personajes se dibujan y se animan dentro de la ventana, y el juego en marcha los va enseñando.

## Qué trae

- `src/apps/neo_est_pix.inc`: el editor de dibujos. Lápiz de tres grosores, goma, relleno, línea, rectángulo, cuentagotas, elegir un trozo (moverlo,
  copiarlo, pegarlo, darle la vuelta, girarlo), dibujar los dos lados a la vez y ver debajo el dibujo anterior.
- Los colores van de 0 a 31 en rojo, verde y azul, que son los tonos de la consola. Cambiar un color lo cambia en todo el dibujo. Se ve cuántos hay
  de los 15 que caben, y «Dejar 15» junta los más parecidos.
- «Traer…» abre un PNG, GIF, BMP o JPEG de tus carpetas, y «Quitar el fondo» hace transparente el color de la esquina.
- Los cuadros de un personaje se añaden, se copian, se quitan y cambian de tamaño. Las animaciones y las cajas se arreglan solas, también en los
  demás personajes que usan la misma imagen.
- `src/apps/neo_est_ani.inc`: el editor de animaciones. Cada paso se añade pulsando en su dibujo, se arrastra para cambiarlo de sitio y se estira para
  que dure más. Encima se ven el cuerpo y el golpe, que se arrastran con el ratón.

## Pruebas

`tests/test_ng_1413.c`: cada herramienta, añadir y quitar cuadros con las animaciones detrás, traer una imagen de más de 200 colores y dejarla en 15,
las cajas, el mando, deshacerlo todo y 1.600 gestos al azar.
