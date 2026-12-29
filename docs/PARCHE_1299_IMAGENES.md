# Parche 1299: las imágenes incrustadas no se vuelven a buscar, y los lienzos guardan su proporción

<!-- SOMA_1299_IMAGENES -->

Va encima del 1298. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

## Qué pasaba

- **Imágenes incrustadas.** Una foto puede ir dentro de la propia página (`src="data:..."`). Para encontrarla ya decodificada se recorría su dirección entera, que es la foto completa en texto: con una de 2 MB, 4 ms cada vez que se usaba en un `drawImage`, además de al colocar y al pintar la página. Un juego con sus dibujos dentro no podía moverse.
- **Lienzos estirados.** En un `<canvas>`, `width` y `height` dicen cuántos puntos tiene, no lo que ocupa. SOMA los tomaba como su tamaño: con `width: 100%` en el CSS se quedaba con el alto del atributo y todo lo dibujado salía deformado. Es la forma normal de poner un lienzo que se adapte a la ventana.

## Qué cambia

- La dirección de una imagen incrustada se reconoce por el sitio que ocupa en la memoria del documento mientras ese texto siga vivo. Si se suelta cualquiera de esos textos, se vuelve a mirar entera una vez.
- Dos imágenes incrustadas casi iguales, puestas una tras otra en el mismo `<img>`, ya no pueden confundirse: antes se comparaban a saltos si caían en el mismo sitio.
- El tamaño de un `<canvas>` sale del CSS y, si solo pone un lado, el otro de la proporción de sus puntos.

## Medidas

| | Antes | Ahora |
|---|---|---|
| Veinte `drawImage` por cuadro de una foto incrustada de 1,4 MB | 15 cuadros por segundo | 55 |

## Pruebas

- `tests/web/1299/lienzo.html`: treinta y un lienzos en línea, en bloque, en filas flexibles, en rejilla, flotando y colocados. Miden lo mismo que en Chrome.
- `tests/web/1299/fotos.html`: fotos incrustadas que cambian y se sueltan, algunas con un solo punto distinto; cada una pinta la suya. También con los comprobadores de memoria.
- Las 461 comprobaciones del navegador, bien.

## Archivos protegidos

`src/apps/web_page.c`, con el permiso del autor del 22 de diciembre para los parches del navegador.
