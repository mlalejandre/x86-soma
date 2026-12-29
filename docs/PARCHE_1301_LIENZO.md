# Parche 1301: de un lienzo se repinta solo lo que cambia

<!-- SOMA_1301_LIENZO -->

Va encima del 1300. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

## Qué pasaba

Un `<canvas>` se volvía a poner en la página entero cada vez que se dibujaba algo en él: escalarlo, mezclarlo con el fondo, redondear sus esquinas. Un reloj, un tablero o un editor cambian unos pocos puntos y pagaban por todos.
Y muchos juegos borran y dibujan en cada cuadro lo mismo que había: tampoco se aprovechaba.

## Qué cambia

El lienzo se mira en cuadros de 64 x 64 puntos. Cada dibujo marca los cuadros que toca, y al pintar la página se calcula la firma solo de los marcados. Cada cuadro se apunta donde cae en la pantalla, con un punto de margen por el
redondeo, así que se repinta la parte en la que hay algo distinto de verdad. Vale para todo lo que dibuja en un lienzo (formas, texto, imágenes, `putImageData`, sombras, filtros, recortes) y también para WebGL, que se mira entero.

## Medidas

Milisegundos de procesador por cuadro para ponerlo en la página, en el banco y sin SSE, como en el equipo:

| | Antes | Ahora |
|---|---|---|
| Lienzo de 1400 x 900 con un rótulo que cambia | 3,4 | 0,2 |
| Lienzo que se borra y se repite, con una pieza que se mueve | 3,0 | 1,6 |
| Foto incrustada, veinte trozos por cuadro | 2,8 | 0,7 |
| Juego, partículas o puntos en JavaScript: cambia casi todo | 2 a 6 | igual |

**Falta verlo en el T480s.**

## Pruebas

- `tests/web/1301/lienzo.html`: seis lienzos (ampliado, reducido, girado, con sombra, redondeado y deformado) y dibujos al azar de once clases, con giros, recortes, sombras, filtros y mezclas. En cada cuadro, la ventana repintada a
  trozos se compara con la pintada entera: ni un punto distinto. Quitando a propósito cualquiera de las seis marcas, la prueba falla.
- `tests/web/1301/igual.html`: borrar y dibujar lo mismo no repinta nada.
- `fluidez.py` tiene dos páginas más: `lienzo_poco` y `lienzo_borra_y_repite`.

## Archivos protegidos

No toca ninguno.
