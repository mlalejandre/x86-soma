# SOMA_1122_MASWEBS - segunda tanda de webs: The Guardian, CNN, Correos, Metro de Madrid, IKEA, Mercadona...

El autor: «deberás probar diferentes webs, cuantas más mejor, así puedes hacer una recopilación de fallos para irlos corrigiendo mediante parches».

Se han abierto unas cuarenta portadas en SOMA y en Chrome, una al lado de la otra. Lo que salía distinto por culpa de SOMA y queda arreglado:

| Donde se vio | Que pasaba | Que era |
|---|---|---|
| cnn.com | la columna principal, de un punto de ancho, con los titulares unos encima de otros | las hojas comprimidas quitan el espacio tras un paréntesis: `minmax(0,1fr)max(340px,33%)`, `var(--b)solid var(--c)`, `url(x)no-repeat`. SOMA lo leía pegado. Afecta a cualquier web hecha con herramientas modernas |
| theguardian.com | la portada en tiras de una columna | `grid-column: title` es de `title-start` a `title-end`; SOMA solo ponía el principio |
| theguardian.com | el aviso de privacidad, en negrita y con el botón a la mitad | una letra que no existe (404) no se cambia por otra más gorda de la misma familia; y un `height: 100%` dentro de lo que no se estira es `auto` |
| ikea.com | botones y títulos sin negrita | `font-weight: clamp(400, var(--x), 700)`: `calc()`, `min()`, `clamp()`... valen ya en cualquier propiedad y dentro de cualquier función, también `rgb(calc(...))` |
| mercadona.es | el título, demasiado gordo | una letra que ya es negrita no se engorda otra vez |
| correos.es | las tarjetas, sin su forma | nombres de elemento de más de 39 letras, cortados |
| metromadrid.es | errores de JavaScript | un guion cambiaba `window`; `window`, `document`, `top` y `location` no se pueden cambiar |
| weather.com | la hora, seis horas atrás | `2026-12-26T18:29:26-0600`. Las fechas se leen ya como en Chrome (51 formas comparadas) |
| weather.com y otras | un error que paraba el guion | faltaban zonas horarias: están las 597 de IANA, con su horario de verano, y los nombres EST, CST, PST... |
| apple.com | un vídeo a la derecha de su sitio | lo que está fuera del flujo y en línea sigue a `text-align` |
| muchas (WordPress) | huecos dobles entre párrafos | un `<p></p>` vacío sumaba su margen en vez de juntarlo |
| samsung.com | un desplegable que perdía la opción elegida al cambiar la lista | la elegida la recuerda la opción |
| metromadrid.es | «Ir» en vez de «IR» | `text-transform` también en botones y desplegables |

Además: `src: url(a.woff2), url(a.woff)` prueba la siguiente si la primera falla; `flex: 1` en una columna sin alto toma el de su contenido; `max()` con más de tres valores; `Object.defineProperty` rechaza lo que no se
puede volver a definir; `iframe.contentWindow.Array` y las demás son las de verdad y no las que haya cambiado la página; `getComputedStyle` dice `column-count`, `aspect-ratio` y todas las sombras.

## Pruebas

`tests/web/1122/*.html`: cada página deja sus líneas en `o` y su `.txt` es lo que da Chrome para las mismas; se comparan una a una (bloque 1122 de `tests/test_motor_web_959.py`, más de 400 valores). `tools/zonas_iana.py` hace
`src/apps/web_zonas.h` con la base de zonas de Linux.

## Lo que falta

`tab-size`, `object-position` en puntos y `font-weight` con decimales no se leen; asignar a `window` en modo estricto no lanza; el alto de línea sigue siendo entero; un `<iframe>` que aún carga no tiene documento y `load` de la
página no lo espera.

**Toca archivos de `protected.txt`**, con el permiso del autor del 25-12: `src/apps/web_page.c`. <!-- SOMA_1130 -->
