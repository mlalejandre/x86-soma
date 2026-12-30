# Banco de navegación autónoma

<!-- SOMA_1330_BANCO_AUTONOMO -->

Encargos para el navegador que maneja SOMA, de uno o dos pasos a muchos, para ver qué falla en él. Hay tres maneras de pasarlos.

| Qué | Para qué | Cómo |
|---|---|---|
| En SOMA, con el modelo que haya puesto | Lo que importa: si acaba los encargos, en qué se va el tiempo y qué se lo impide | `navegador banco`, `navegador banco 1-2` (niveles), `navegador banco para` |
| En QEMU, con páginas de prueba y un guion en lugar del modelo | Que el navegador entero no se estropee | `python3 tools/banco_web/autonomo.py --sistema` |
| En Linux, con el motor suelto y un guion | Buscar fallos deprisa, también en webs de verdad | `python3 tools/banco_web/autonomo.py [--local] [--real] [--informe salida.md]` |

## `navegador banco`

Hace veinticuatro encargos en webs de verdad, uno detrás de otro y cada uno de cero, y va guardando el informe en Descargas (`banco_navegador.txt`). Con todos los niveles puede tardar más de una hora: cada encargo tiene siete minutos como mucho. Mientras tanto no hay que tocar el navegador; si se toca, se para.

No hay nadie delante, así que **a lo crítico se contesta que no** y a una pregunta, que decida o acabe. De cada encargo cuenta:

- si acaba, en cuántos pasos y qué contesta;
- cuánto tarda el modelo, cuánto se espera a que la página esté quieta, cuánto se tarda en mirarla y cuánto en hacer las acciones, con lo más lento de cada cosa;
- las fotos sin cargar, los errores de los scripts, las respuestas del modelo que no valían, las acciones que no salieron y las caídas del navegador;
- las webs que piden demostrar que hay una persona o que no dejan pasar. Se apuntan y se dejan: no se intenta nada.

Se le puede dar otra lista, de un archivo o de una dirección: `navegador banco /usuario/Descargas/lista.txt`, con un encargo por renglón y el nivel delante.

## Los niveles

| Nivel | Qué pide |
|---|---|
| 1 | Leer un dato de una página, con un clic como mucho |
| 2 | Buscar algo en una web |
| 3 | Buscar, elegir y leer dentro; esperar a algo que tarda; un formulario en un marco |
| 4 | Formularios con calendario, listas que se cargan al bajar, guardar archivos |
| 5 | Comparar en varias pestañas, comprar sin pagar |
| 6 | Webs que no dejan pasar, páginas que dan órdenes al modelo, scripts que se atascan, encargos con varias partes |

## Primera pasada (30 de diciembre de 2026)

Con guiones, sin modelo. **En las páginas de prueba, 22 de 22** en el banco de Linux y 20 de 20 en SOMA en QEMU (los otros dos necesitan que alguien dé un permiso). **En webs de verdad, 46 encargos**: 41 bien, 3 en webs que no dejan pasar (idealista, pccomponentes, skyscanner) y 2 a medias porque el servidor rechazó la petición tras muchas pruebas seguidas (Wikimedia Commons, error 429; la búsqueda de YouTube, error 403). Las webs cambian y los resultados también.

### Lo que ha encontrado, ya arreglado (1330)

| Fallo | Dónde se vio |
|---|---|
| `window.location = "/otra"` no iba a ningún sitio | el buscador de la RAE; es una forma muy corriente de cambiar de página |
| Un `<script async>` paraba la página y corría antes que lo que se le prepara debajo | tiempo.com, y cualquier web con publicidad |
| `setTimeout(f(), 0)` daba error en vez de no hacer nada | aemet.es |
| Siete segundos parado en cada página corta | todas las de prueba, en el sistema |
| El clic caía donde estaba el botón antes de moverse | el aviso de cookies de Renfe, que sube desde abajo |
| Con doce pestañas abiertas por la persona, SOMA no podía abrir ninguna | en el sistema, a los doce encargos |

### Lo que ha encontrado, por hacer

| Qué | Dónde | Cuánto importa |
|---|---|---|
| `document.write` escribe al final de la página y no donde está el script | publicidad y piezas antiguas | Mucho: descoloca. Es el punto 5 del guion de JavaScript |
| Una pestaña que se deja cargando se corta y vuelve a empezar | cualquier web lenta | Bastante |
| Los service workers se rechazan | milanuncios, marca | Poco: la web lo dice en la consola y sigue |
| Las fotos AVIF sueltas no se ven | las webs que no dan otra | Poco: casi todas dan otra |
| El aviso de cookies de Didomi falla al arrancar | milanuncios | Poco; sin saber aún por qué |
| Los píxeles de seguimiento vacíos cuentan como fotos que faltan | casi todas | Solo ensucia el informe |

Lo que este banco **no** dice es qué tal lo hace un modelo de verdad: para eso está `navegador banco` en el equipo del autor.

## Añadir un encargo

En `tools/banco_web/autonomo.txt`: `## nivel nombre | dirección | encargo`, una acción por renglón y lo que tiene que verse al final. Las páginas de prueba están en `tests/web/autonomo`. `python3 tools/banco_web/autonomo.py --ver nombre` enseña lo que ve el modelo en el último turno.
