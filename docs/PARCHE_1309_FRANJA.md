# Parche 1309: una cabecera que deja de ser de cristal no deja rastro

<!-- SOMA_1309_FRANJA -->

Va encima del 1308. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

Arreglo del 1305. Una cabecera con `backdrop-filter` se pinta de remiendo, con lo que tiene debajo. Si la página le quitaba el desenfoque, o la cambiaba de tamaño, podía quedar bajo ella una franja
con la página de antes: el rectángulo del remiendo es mayor que lo que se ve cuando de la cabecera cuelga un menú escondido, y ahí no cambia ninguna firma. Se vio en elcorteingles.es.

Ahora se recuerda qué remiendos hay puestos (`s_rem`, `web_vivos.inc`), y el que deja de serlo limpia su rectángulo entero.

## Comprobado

`tests/web/1309/quita.html` lo reproducía con las cuatro primeras semillas; ahora, 16 semillas con `BANCO_VENTANA=3`, mal 0. `test_motor_web_959 --solo=1309`.

`prueba_compositor_1033.py` admite en la página de cabeceras hasta 3 niveles de 255: el borde de una sombra puede variar uno o dos según se mezcle la capa de los fijos o se pinte todo de una vez.

## Archivos protegidos

Ninguno.
