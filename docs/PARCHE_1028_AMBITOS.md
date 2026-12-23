# Parche 1028: el JavaScript de las webs gasta un 15 % menos de procesador al cargar

<!-- SOMA_1028_AMBITOS -->

Primer parche de la tanda de velocidad del navegador. Lo primero fue poder medir: la misma web, cargada dos veces de la red, tarda cosas
distintas. `BANCO_GRABA=carpeta` guarda lo que contesta la red y `BANCO_REPITE=carpeta` lo repite sin red ni esperas, y
`tools/banco_web/velocidad.py` lo hace con diez webs y compara dos medidas.

## Qué pasaba

En una web de hoy casi todo el tiempo de carga es JavaScript. En la portada de la BBC se reservaban 1,5 GB para quedarse con unos 100 MB, y
el 60 % eran **ámbitos**: las variables de cada llamada a una función. Solo había que guardarlos si dentro se creaba otra función, pero se
decidía mirando el texto (si la función *contiene* otra), no lo que pasaba. Una función con un `if` que casi nunca crea un cierre pagaba siempre.

## Qué se hace

- Al crear una función se apunta su ámbito y todos los de fuera (`scope_capta`, `capt`).
- Al acabar la llamada, el bloque, la vuelta del bucle, el `switch` o el `catch`, un ámbito sin apuntar vuelve a la lista de libres
  (`scope_suelta`, `js_gc_free`) y no cuenta para la siguiente recogida. Si se sale con una excepción, lo recoge el recogedor, como antes.
- El enlace de la lista de libres se guarda del revés. El recogedor es conservador (todo lo que parezca un puntero lo es) y un puntero viejo
  de la pila a un bloque libre le hacía seguir la lista entera y dar por vivo lo que no lo estaba.

## Medidas

Milisegundos de procesador hasta el aviso de «cargada», la mejor de dos cargas, en la máquina de pruebas (el ThinkPad no es esa máquina: valen
las proporciones):

| Web | Antes | Después |
|---|---:|---:|
| bbc.com | 4153 | 2448 |
| elmundo.es | 1497 | 1257 |
| marca.com | 2508 | 2336 |
| rtve.es | 1785 | 1682 |
| booking.com | 104 | 103 |
| aemet.es | 2985 | 2495 |
| github.com | 893 | 805 |
| Wikipedia (Lince ibérico) | 344 | 294 |
| elcorteingles.es | 9972 | 9078 |
| youtube.com | 1326 | 1272 |
| **Total** | **25567** | **21770** |

La BBC varía mucho de una carga a otra (con este cambio se han visto de 2,4 a 4,0 s): su cifra es la menos fiable. En booking.com la carga
grabada se queda en una página de comprobación, así que no dice nada.

## Pruebas

- `tests/web/1028_ambitos.html` (también en Chrome): todas las formas de quedarse una variable (bucles, `catch`, `switch`, clases, generadores,
  `async`, `arguments`, `eval`, valores por defecto), con mucha basura por medio para que lo liberado se reutilice. Si se quita la
  comprobación de `capt`, el motor se cae en ella.
- Con ASan y lo liberado en cuarentena (`SAN=1 HL_GC_QUAR=1`), y con una recogida cada 40 reservas.

Con ASan, `964_animaciones.html` da un fallo de tiempos (0,004 s en vez de 0) que ya daba antes de este parche: el motor vigilado va más lento.

Hace falta compilar (`make`).

`docs/INDICE.md` no va en este parche: se rehace con `python3 tools/indice_docs.py` cuando estén puestos los que se quieran.
