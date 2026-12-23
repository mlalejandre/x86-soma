# Parche 1032: el navegador reproduce los vídeos de las webs dentro de la página, también los que usan MediaSource

<!-- SOMA_1032_VIDEO -->

Cuarto parche de la tanda del navegador y el primero de vídeo.

## Qué pasaba

SOMA ya reproducía un `<video src="….mp4">` (832), pero lo hacía la ventana y no la página: para el JavaScript, `play()` no hacía nada y no había eventos. Casi ninguna web sirve hoy un archivo suelto. Un reproductor trae trozos de pocos segundos, elige la calidad según la red y se los da al navegador con MediaSource, que no existía.

## Cómo va

| Parte | Dónde | Qué hace |
|---|---|---|
| Elemento y MediaSource | `web_js_medios.js` | La cuenta de estados y eventos de cada elemento |
| Trozos | `web_mse.inc` | Lee el MP4 fragmentado, guarda las muestras por tiempo, sustituye las que se pisan y da los tramos que hay |
| Puente | `web_medios.inc` | Dice cómo tiene que estar el reproductor: qué suena, desde dónde, en pausa o no, volumen y sitio en la página |
| Tubo | `web_r3.c` | 4 MB por los que pasa el flujo, vuelto a empaquetar en Matroska, del proceso del navegador al del vídeo |
| Ventana | `browser.c`, `md_hilo` | Mira eso 25 veces por segundo, lo cumple y cuenta por dónde va |

El motor no manda órdenes: publica un estado y la ventana lo iguala. Si se pierde un aviso no pasa nada, porque el siguiente lleva lo mismo.

**La imagen.** La página pinta el sitio del vídeo de un color reservado y el núcleo pone la imagen solo en los píxeles que siguen siendo de ese color. Por eso un botón, un título o un anuncio que la web coloca encima se ve encima.

**Un vídeo a la vez.** Suena un elemento en todo el sistema. Al poner otro, el anterior se pausa y su página lo sabe. Una página no le quita el sonido a YouTube o a Media si nadie ha tocado nada en ella.

**Sin tocar, sin sonido.** Un vídeo con sonido no empieza solo: `play()` contesta `NotAllowedError`, como en Chrome. Muchas webs lo esperan y lo reintentan en silencio.

## Lo que salió al probar con webs de verdad

- **La red de los workers.** Los reproductores piden los trozos desde un worker, y esa petición paraba la página entera hasta tener la respuesta. En twitch.tv eran pausas de tres y cuatro segundos seguidas. Ahora va por la misma red sin esperas que la página.
- **La pila de las descargas.** Cada descarga corre en una pila propia de 128 KiB y solo `do_hop_ck` ya ocupa 84. Con una redirección se pasaba. No daba un error: pisaba el bloque de memoria de debajo, y el fallo aparecía en otro sitio y más tarde. Medido: 136 KiB en w3schools.com, 138 en pexels.com y en elmundo.es. Puede ser la causa de cierres del navegador que parecían al azar.
- **La profundidad de las llamadas.** React recorre el árbol llamándose a sí mismo; con el tope de 800, twitch.tv daba «Maximum call stack size exceeded» y volvía a empezar.
- **Las medidas.** Un `<video>` sin ancho ni alto ocupaba 300x150 siempre, y los `<iframe>` con `aspect-ratio`, que es como se incrustan casi todos los vídeos, salían aplastados.

## Comprobado

- `tests/web/1032/video.html` (en `test_motor_web_959.py`, 23 comprobaciones): los mismos resultados que Chrome 1:1, salvo lo que depende del reloj. También con ASan y UBSan.
- `test_vplay_252.py`: tres casos nuevos con un flujo en directo que empieza en pausa y a mitad.
- Con el motor y la red de verdad: twitch.tv reproduce el directo de portada a 720p y sigue; plyr.io, videojs.com, hls.js y dash.js cargan sus demostraciones. El flujo que sale se ha pasado por ffprobe y se decodifica entero.
- En QEMU: MediaSource con saltos en marcha y en pausa, cambio de calidad y final; un archivo suelto con sus mandos; y tres vídeos en una página, cada uno manejado de una forma.
- Las diez webs grabadas salen iguales, píxel a píxel, que con el 1031.

## Límites

- Sin pantalla completa: el botón de la web no hace nada todavía.
- En MediaSource, solo MP4 con H.264, AAC u Opus. WebM (VP9, AV1) se contesta que no, y las webs mandan H.264.
- La velocidad de reproducción es siempre 1x.
- Vídeos con protección (DRM): no. La web recibe el error que espera.
- YouTube no se ha podido probar desde aquí: a esta máquina le pide demostrar que no es un robot. Hay que verlo en el T480s.
