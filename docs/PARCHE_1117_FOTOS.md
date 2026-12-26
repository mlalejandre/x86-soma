# SOMA_1117_FOTOS - las fotos grandes, enteras y nitidas

El autor: «imágenes con una resolución alta o muy pesadas no se cargan totalmente, solo una franja».

## Que pasaba

- Cada imagen tenia **10 segundos en total y 8 MB**. Lo que no hubiera llegado se cortaba sin avisar, y el decodificador pintaba lo que habia: la franja de arriba.
- Una imagen abierta directamente iba con los topes de una pagina: 3 MB.
- Mas de 24 megapixeles no se decodificaban, y un JPEG de 48 guardaba 144 MB de coeficientes.
- Todas se guardaban con 0,8 megapixeles como mucho: una foto a lo ancho de la ventana salia borrosa.

## Que cambia

- **Mientras sigan llegando datos, no se corta** (`rq.sigue`): el plazo cuenta desde lo ultimo recibido, con diez minutos como mucho. En HTTP/2 cuenta lo que trae la conexion, aunque sea de otra foto. Tambien para
  paginas, hojas de estilo, scripts y tipos de letra. Hasta 96 MB por foto, y las paginas, de 3 a 16 MB.
- **Si se corta a medias, sigue desde donde iba** (`Range`), hasta tres veces. Si el servidor no sabe, se pide entera.
- **Hasta 256 megapixeles** en JPEG y PNG, saliendo ya reducidos. Un JPEG normal pasa cada bloque a puntos segun lo lee, sin guardar los coeficientes: gasta mucho menos con cualquier foto.
- **Nitidas**: se guarda lo que haga falta para verla a su tamano, hasta una octava parte de la memoria libre para imagenes (16 megapixeles). Al maquetar se reduce lo que sobre, como antes.
- Un PNG manipulado, con una profundidad que no existe para su tipo de color, hacia leer fuera de la fila (de antes, dentro del proceso aislado). Se rechaza.

## Pruebas

`tests/web/fotos_1117.html` (bloque 1117 de `tests/test_motor_web_959.py`): una de 9,6 MB que tarda 11,5 s, una cortada una vez, otra dos, un servidor que no sabe seguir y una de 26 MB. Con el codigo de antes fallan
las cinco. 6300 archivos JPEG y PNG estropeados al azar, a tamanos al azar, bajo ASan y UBSan. Las pruebas de JPEG de antes (342 y 844) dan los mismos puntos.

## Lo que no hace

AVIF y HEIC siguen sin verse. Un WebP o un GIF, hasta 24 megapixeles.

**Toca archivos de `protected.txt`**, con el permiso del autor del 25-12: `src/apps/web_net.c`, `src/apps/web_page.c`. <!-- SOMA_1130 -->
