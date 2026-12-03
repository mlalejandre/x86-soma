# Parche 454: corrector ortográfico en el procesador de textos

Sexto parche de la serie del procesador de textos (431 letra, 439 párrafo, 440 página, 444 tablas, 445 imágenes). Revisa la
ortografía en español mientras se escribe, como Word o LibreOffice, sin conexión y sin mandar el texto a ningún sitio.

## El diccionario

`third_party/ortografia_es`: el **es_ES 2.9 de LibreOffice** (RLA-ES), tal cual (`es.aff` las reglas, `es.dic` unas 58.000
entradas). Triple licencia a elegir; SOMA lo usa bajo la MPL 1.1 (ver `LEEME.md` y `LICENCIA.txt`). No son `.c` ni `.h`, así que
no entran en la región de las fuentes (SRCFS).

Va **incrustado en el núcleo** con `.incbin` (`src/apps/ortografia_sis.c`, como la fuente de la web): unos 900 KiB de datos
de solo lectura. Se lee la primera vez que hace falta (unos milisegundos) y se queda en memoria (unos 4 MiB).

## El corrector (`src/apps/ortografia.c`)

Núcleo puro, sin el sistema ni la biblioteca de C (se prueba en el anfitrión), que lee el formato de **Hunspell**:

- **Afijos**: `PFX` y `SFX` con sus condiciones (`[aeiou]`, `[^r]`…), lo que quitan y lo que ponen, y el producto cruzado
  (prefijo + sufijo cuando los dos lo permiten). **Sufijos dobles** por las clases de continuación (`/xy` en el añadido): así salen
  los pronombres pegados («dímelo», «haciéndolo»).
- Comprobar una palabra: está tal cual, o quitando un sufijo (y otro), o un prefijo (y un sufijo) queda una raíz que tiene esas
  banderas. Los afijos se buscan por su última (o primera) letra en índices ordenados; las palabras, en una tabla hash.
- **Mayúsculas** como Hunspell: «Casa» vale si vale «casa»; «ESPAÑA», «ONU» y lo escrito todo en mayúsculas no se revisan (como
  Word); un nombre propio («España») no vale en minúscula.
- No se revisa lo que lleva cifras, ni las palabras de más de 64 letras.
- Coincide con **spylls** (la versión en Python de Hunspell) en 40.000 palabras de prueba (formas buenas y estropeadas).

**Sugerencias**, de las más probables a las menos, hasta llenar las que se piden y con un tope de trabajo (30.000 pruebas):

1. la mayúscula («españa» → España);
2. `REP` del `.aff` (errores típicos: «ke» → que);
3. una tilde (`MAP`: «cancion» → canción);
4. las confusiones del español: la h muda, b/v, g/j, ll/y, c/s/z, x/s, r/rr, m/n, k/qu, q/qu, cc/c, cada una también con una tilde
   («aciendo» → haciendo, «yamar» → llamar, «biaje» → viaje);
5. dos tildes; dos letras cambiadas de sitio; una de más; una cambiada (por las de `TRY`, de más a menos frecuentes); una de menos;
6. dos palabras («estacasa» → esta casa; las partes de una o dos letras, solo las que son palabras de verdad).

Se devuelven con las mayúsculas de la palabra («Cancion» → Canción).

**Diccionario personal**: `or_anade` / `or_quita` (solo lo añadido se puede quitar). En SOMA se guarda en
`/usuario/.diccionario_personal`, una palabra por línea, y se lee al cargar.

## En la ventana

- Las palabras mal escritas, con una **línea ondulada roja** debajo. La que se está escribiendo (el cursor al final de ella) no se
  marca hasta salir de ella. No se revisa el texto en letra de máquina (código), ni lo que tiene `@`, `/`, `\`, `_`, cifras o un
  punto entre letras (`www.algo.com`, `pepe@correo.es`, `C:\Windows`). Lo que no se pinta en el PDF.
- El **pie** cuenta las faltas del cuerpo («3 faltas de ortografía»); un clic ahí va a la siguiente.
- **Botón derecho** en una palabra subrayada: sus sugerencias (en negrita), *Añadir «palabra» al diccionario*, *Omitir todo* (en
  esta sesión) y lo de siempre (cortar, copiar, pegar, párrafo, IA). La sugerencia sustituye a la palabra con el formato de su
  primera letra, en un paso que se deshace.
- *Archivo*: **Revisar la ortografía al escribir** (sí/no) y **Siguiente falta de ortografía** (elige la palabra, desde el cursor
  y dando la vuelta, y abre su menú).

### Velocidad

- Lo que ya se ha comprobado se recuerda (8.192 palabras, por su hash; se vacía si cambia el diccionario personal o lo omitido):
  pintar un documento con el corrector cuesta lo mismo que sin él (`test_docgui_454` lo mide).
- Comprobar una palabra nueva: unos 4 µs. Sugerir: unos 12 ms (solo al abrir el menú).
- Las faltas del pie se cuentan al cambiar el documento; en uno largo (más de 3.000 palabras), como mucho cada 0,7 s
  (`doc_gui_tick` pide el repintado cuando toca).

## La orden

```
textos ortografia                          las faltas del documento abierto (las 30 primeras, con sugerencias)
textos ortografia cancion casa ke          bien o mal, y las sugerencias
textos ortografia anadir Pepiño            al diccionario personal (quitar: lo saca)
textos ortografia personal                 lo que tiene
```

## Pruebas

- `tests/test_ortografia_454.c`: 400 palabras (240 bien y 160 mal) con la respuesta de spylls; formas con afijos, mayúsculas,
  siglas, cifras; las sugerencias de los errores más comunes en su puesto; el diccionario personal; entradas rotas (UTF-8 cortado,
  palabras de 300 letras, un `.aff` recortado); tiempos. Con AddressSanitizer y UBSan.
- `tests/test_docgui_454.c`: la ventana pintada en el anfitrión con el diccionario de verdad: el subrayado (y la palabra que se
  escribe), mayúsculas y nombres propios, el menú de sugerencias y el cambio (con negrita, deshacer y rehacer), omitir, añadir (y
  el archivo), lo que no se revisa, la siguiente desde el pie, sí/no, y lo que tarda en un documento de 120 párrafos.
- Las pruebas antiguas de la ventana (368, 431, 439, 440, 444, 445) siguen igual: en ellas el diccionario no se carga
  (`g_ort_host_on`), así que no hay subrayados.

Hace falta compilar (`make`): cambian el núcleo y el `Makefile`.
