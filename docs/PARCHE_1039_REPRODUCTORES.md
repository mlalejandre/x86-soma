# Parche 1039: los reproductores de las webs de vídeo arrancan, y hay subtítulos

<!-- SOMA_1039_REPRODUCTORES -->

## Qué pasaba

Las webs con vídeo eran las que más fallaban. Se ha seguido paso a paso lo que hacen los reproductores de Dailymotion y de Vimeo hasta que arranca la imagen, comparando con Chrome en cada paso. Ninguno se paraba por el vídeo en sí: se paraban antes, por piezas sueltas del navegador que muchas otras webs usan también.

## Qué se ha arreglado

**En el reproductor de Dailymotion**, en el orden en que iban apareciendo:

1. `window.name` se cortaba a 63 letras, y ahí guarda el reproductor su configuración.
2. El `onload` de sus hojas de estilo usa `media` a secas. Dentro de un atributo así se ven las propiedades del elemento, de su formulario y del documento.
3. Los marcos en blanco que la página escribe con `document.write` no ejecutaban el `onload` de su `<body>`. A un `<script src>` metido desde fuera en uno de esos marcos, que SOMA no puede ejecutar ahí, se le avisa ahora de que no ha cargado, y el reproductor sigue adelante.
4. La caja del vídeo es un `display: table` con un hijo colocado con `position: absolute`: medía 0x0.
5. La portada del vídeo es una imagen oculta que se enseña al llegar. Nunca se pedía, y tapaba el reproductor.
6. Para saber si puede arrancar solo, prueba con un vídeo de 2 KB escrito en la propia página (`data:`). No se sabían reproducir.

**En el de Vimeo**: exige que `video.textTracks` sea una lista de pistas de verdad, y si no, da por hecho que el navegador no puede ver el vídeo. De ahí salen los subtítulos. Su aviso de cookies (Transcend, que usan muchas webs) envuelve una por una las propiedades de la casa y se paraba en la primera que no encontraba en su sitio.

## Subtítulos

`src/apps/web_js_subtitulos.js`. Lee WebVTT, lleva la cuenta de qué frase toca y lanza `enter`, `exit` y `cuechange`. La pista que está en `showing` la pinta SOMA encima de la imagen, partida a lo ancho del vídeo. De la colocación solo se entiende arriba o abajo; no se leen los estilos ni las regiones del archivo.

## Vídeos en memoria y en trozos

`msb_entero` (`web_mse.inc`) lee las tablas de un MP4 corriente que está en memoria y lo mete en el mismo sitio que los trozos de MediaSource. Un MP4 en trozos dado por su dirección se baja en pedazos de 1 MB, con unos 40 segundos por delante. Solo hacia delante: saltar muy lejos obliga a esperar a que llegue hasta ahí.

## Imágenes ocultas

Se cargan las que alguien espera: con un oyente de `load` o `error`, con `onload` en el HTML, o porque el guion pregunta por `complete` o `naturalWidth`. Las demás siguen sin pedirse, para no gastar red. `loading=lazy` se respeta.

## Cómo queda la página

- Tablas: lo suelto que va seguido va a una sola celda, las celdas sin fila a una fila, y lo que es de tabla sin tabla, a una tabla. Las celdas con `vertical-align: baseline` se alinean por su primera línea.
- `-webkit-line-clamp` cuenta también las líneas de los bloques de dentro, y solo vale en `-webkit-box` vertical.
- Una caja en línea que recorta lo suyo, una imagen con margen o un `<textarea>` se apoyan donde en Chrome.

## Comprobado

- `tests/web/1039_reproductores.html`: 173 comprobaciones, las mismas en Chrome y en SOMA. Las medidas se tomaron de Chrome.
- La batería del motor entera, también con los comprobadores de memoria, y 1.200 MP4 estropeados al azar sin ningún acceso malo.
- En las diez webs grabadas, cada pasada corta de estilos y de colocación da lo mismo que la entera.
- En QEMU: un vídeo en trozos con subtítulos y otro `blob:` con sus mandos.
- En la web de verdad, con el motor en Linux: un vídeo de Dailymotion llegó a 17 segundos y uno de Vimeo a 9. Vimeo empezó después a pedir que se demuestre que se es una persona, y ahí se dejó.

## Qué no hace

- Los vídeos con DRM (Netflix, y parte de Vimeo).
- Sonidos en `data:` o `blob:` que no sean MP4 (MP3, WAV).
- Dos vídeos a la vez: suena y se ve uno.
