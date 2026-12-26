# SOMA_1119_ESTILOS - lo que fallaba en cincuenta webs

El autor: «deberás probar diferentes webs cuantas más mejor, así puedes hacer una recopilación de fallos». Primera tanda: cada web en SOMA y en Chrome, una captura al lado de la otra.

## Que cambia

| Donde se vio | Que pasaba | Que hace ahora |
|---|---|---|
| ine.es | La portada salia vacia: rellena un `<iframe>` con un formulario (`target`) y luego lee el documento del marco | `target` y `formtarget` van a un marco con nombre, `window.open` tambien, y `contentDocument` de un marco del mismo sitio da una copia al dia de su documento |
| ine.es | Es una pagina sin `<!doctype>`: Chrome la coloca con las reglas antiguas | `document.compatMode`, los altos en % y el margen de lo que lleva dentro, como en Chrome |
| 20minutos.es | Ningun icono: estan en otro archivo (`<use href="iconos.svg#menu">`) | Se piden una vez por archivo y pagina, solo del mismo sitio |
| civitatis.com | Se cerraba el proceso del navegador por un estilo sin valor | Se salta |
| archive.org | Botones que no salian: `clip-path: none` no deshacia un recorte | Lo deshace |
| filmaffinity.com | «sin memoria para mas imagenes» con fotos grandes (venia del 1117) | Antes de rendirse, encoge las que ya tiene |
| Google Fonts | Bajaba letras enteras de 124 KB en vez de los trozos de 10-20 | Pide WOFF2 por trozos |
| boe.es | `background-size: auto 40px` deformaba el logotipo | Guarda la proporcion |
| aemet.es | Un icono con `margin: auto` en la linea se iba al centro | En la linea y flotando, `auto` es cero |
| bing.com | El texto escondido de los botones (`text-indent`) se veia | Se esconde |
| pexels.com | Los caracteres sin ancho separaban las letras con `letter-spacing` | No |
| pexels.com, kayak.es | Campos y fotos que se salian de una fila flexible | Minimo automatico de campos y fotos: 42 casos iguales que Chrome |
| Todas | La letra de las paginas salia mas gruesa y oscura que en Chrome | Menos contraste, solo en las paginas |
| Todas | `element.style` se quedaba en 160 propiedades y nombres de 47 letras | Sin tope |
| Precios | `Intl` redondeaba 1,005 como el numero binario | Como ICU: 400 casos al azar iguales que Node |

## Pruebas

Bloque 1119 de `tests/test_motor_web_959.py`: `estilos_1119.html`, `destinos_1119.html`, `antigua_1119.html` e `iconos_1119.html`.

## Lo que no hace

Lo que una pagina escriba en el documento de un marco no llega al marco: es una copia para leer. Los dibujos de otro archivo, solo del mismo sitio (Chrome igual) y hasta 24 archivos a la vez.

**Toca archivos de `protected.txt`**, con el permiso del autor del 25-12: `src/apps/web_net.c`, `src/apps/web_page.c`, `src/user/websvc.c`. <!-- SOMA_1130 -->
