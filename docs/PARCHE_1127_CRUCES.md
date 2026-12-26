# SOMA_1127_CRUCES - el HTML mal escrito, entendido como lo entiende Chrome

En berkshirehathaway.com el título salía partido: una «B» sola en el centro y el resto debajo, a la izquierda. La página pone `<b><font><p align=center>B</font>...`: cierra la letra con un párrafo abierto dentro. SOMA cerraba
también el párrafo. La norma de HTML dice exactamente qué hacer con cada etiqueta cruzada, sin cerrar o fuera de sitio, y ahora SOMA lo hace.

## Qué cambia

- **Letras cruzadas** (`<b><p>uno</b> dos</p>`): el «algoritmo de la agencia de adopción». La letra se reparte entre los bloques y no los cierra.
- **Letras sin cerrar**: `<p><b>uno<p>dos` sigue en negrita en el segundo párrafo. Una celda, un título o un `<object>` no dejan salir ni entrar a las de fuera.
- **Un cierre suelto** (`</span>`, `</label>`, `</mi-elemento>`) no atraviesa un bloque.
- **Tablas mal hechas**: el texto o las etiquetas sueltas dentro de `<table>` van delante de ella, y ya no en una celda inventada. `<tr>` y `<td>` sin tabla no se tienen en cuenta. `<table><td>` lleva su `<tbody>` y su `<tr>`.
- `<select>`, listas, botones, `</h2>` que cierra un `<h3>`, `</form>`, `</template>` y `<noscript>` después de `</head>`, igual.
- En `DOMParser` no hay guiones y `<noscript>` se lee como lo demás.
- `outerHTML = ...` lee el texto según dónde esté el elemento (una fila, dentro de una tabla).

Está en `web_html_cruces.inc`. No guarda las marcas de la norma: cada letra abierta apunta en qué celda, título u object se abrió, y fuera de él no se ve.

Queda distinto a propósito un `<form>` suelto dentro de `<table>`: en Chrome se queda vacío y sus campos se apuntan aparte; en SOMA siguen dentro, que es como se envían.

## Las partes de la dirección de un enlace

`enlace.search = 'x=1'` cambia ese trozo y deja lo demás. SOMA escribía la dirección entera: `x=1` pasaba a ser el enlace. Lo mismo con `hash`, `pathname`, `host`, `port` y `protocol`. Muchas bibliotecas parten las direcciones con
un `<a>` suelto; la de entrar con cuenta en rtve.es pedía `rtve.es/ver=...`. También `String(enlace)` da su dirección.

## Medido

- 40 portadas de verdad (El Mundo, Marca, BOE, RTVE, IKEA, Renfe, trivago...), leídas en los dos: el mismo árbol, etiqueta a etiqueta.
- Sopas de etiquetas al azar, unas 1.500 por familia. Bloques con letras, y tablas: ninguna diferencia. Listas, títulos y botones: ninguna. Con `<select>`: 7. Con `<svg>` y `<math>` mezclados: 39.

## Pruebas

Bloque 1127 de `tests/test_motor_web_959.py`: 40 cruces escritos a mano, 500 sopas hechas siempre igual y 145 cambios de direcciones, con lo que da Chrome.

No se ha tocado ningún archivo protegido.
