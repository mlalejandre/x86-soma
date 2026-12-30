# El JavaScript de las webs pesadas: plan, medidas y otros puntos de mejora del navegador

<!-- SOMA_1310_MEDIDORES -->

Informe del 29 de diciembre de 2026, hecho sobre el parche 1309, y su puesta en marcha. Las herramientas con que se midió están en `tools/banco_web/` desde el 1310; los nombres que da el apartado 8
son los del día del informe, y a la derecha de esta tabla están los de ahora.

| Paso | Qué | Estado |
|---|---|---|
| **A1** | test262 como prueba | hecho: [1310](PARCHE_1310_MEDIDORES.md) |
| **A2** | los medidores, en el repositorio | hecho: [1310](PARCHE_1310_MEDIDORES.md) |
| **A3** | poder ejecutar de las dos maneras | hecho: [1314](PARCHE_1314_INSTRUCCIONES.md) y [1326](PARCHE_1326_MEMORIA_JS.md): `navegador js arbol` y `navegador js instrucciones`; `BANCO_JS=arbol` en el banco |
| **B1** | memoria nueva sin tocarla antes de usarla | hecho: [1311](PARCHE_1311_MEMORIA.md) |
| **B2** | `JSON.stringify` y `JSON.parse` | hecho: [1312](PARCHE_1312_JSON.md); escribir, a 1,5 veces de Chrome sin compilador; leer, a 2,2 (lo que falta es memoria: paso D) |
| **B3** | arranque del JavaScript de cada documento | hecho en parte: [1321](PARCHE_1321_ARRANQUE.md): 30 ms la página vacía y 21 ms cada marco (el objetivo eran 15) |
| **B4** | `Object.keys`, `for-in`, `hasOwnProperty` | hecho: [1313](PARCHE_1313_CLAVES.md); lo que falta es el bucle (paso C) |
| **B5** | `apply`, `arguments` y `...` | hecho con el paso C |
| **B6** | crear elementos desde JavaScript | hecho en parte: [1316](PARCHE_1316_VIVO.md) y [1317](PARCHE_1317_RECORRIDOS.md); crear elementos queda a 1,7 veces de Chrome sin compilador |
| **B7** | medir las pausas del recolector | hecho: [1311](PARCHE_1311_MEMORIA.md) y [1326](PARCHE_1326_MEMORIA_JS.md): `navegador fluidez` y `BANCO_MIDE` |
| **C** | compilar cada función a instrucciones | C0 a C5 hechos: [1314](PARCHE_1314_INSTRUCCIONES.md) |
| **D** | valores de 8 bytes, enteros, caché en disco, recolector | |

| En el informe | En el repositorio |
|---|---|
| `t262_corre.py`, `t262_resumen.py` | `python3 tools/banco_web/t262.py [--resumen]`; la lista de las que fallan, en `tests/t262_fallan.txt` |
| `ritmo_chrome.py`, `ritmo2.html`, `ritmo_dom.html` | `python3 tools/banco_web/ritmos.py --chrome` da la tabla del 3.3 |
| `reparto_perfil.py` | `python3 tools/banco_web/reparto.py` da la del 3.2 |
| `vivo_una.py`, `vivo_resumen.py` | `python3 tools/banco_web/en_vivo.py URL` y `--resumen` |
| `sonda.html`, `sonda_compara.py` | `python3 tools/banco_web/sonda.py` |

## 1. Resumen

1. **En las webs pesadas, entre el 55 y el 80 % del trabajo del motor es JavaScript**, y de eso la mayor parte es el intérprete recorriendo el árbol del programa. El recolector de memoria se lleva entre un 7 y un 12 %.
2. **El intérprete es 2,1 veces más lento que el de Chrome con el compilador apagado** (su intérprete de instrucciones) y entre 16 y 21 veces más lento que Chrome normal, en 41 pruebas pequeñas. En cargas de webs de verdad la distancia es mucho menor: **SOMA gasta entre 1 y 2,2 veces el tiempo del hilo principal de Chrome** en la misma web y la misma máquina.
3. **El paso que más da es compilar cada función a instrucciones propias** en vez de recorrer el árbol. Objetivo razonable: quedar a 1,2 veces de Chrome sin compilador, lo que quita entre un 20 y un 30 % del trabajo total en las webs pesadas. Es un trabajo de entre 6 y 10 parches que se puede entregar por partes sin romper nada, porque el intérprete actual se queda de reserva.
4. **Antes de eso hay cosas baratas que se notan ya**: `JSON.stringify` es 8 veces más lento que en Chrome, arrancar el JavaScript de cada documento cuesta entre 32 y 50 ms y 12 MB (cada marco de anuncios lo paga), y reservar memoria nueva recorre cada trozo entero.
5. **Fuera de la velocidad han salido fallos que importan más de lo que parecen**:
   - Un documento no puede pasar de 60.000 nodos. A partir de ahí `document.createElement` devuelve `null` y la página se rompe. Una tarea que crea y tira nodos lo alcanza aunque no los use.
   - El analizador de HTML lee la página entera antes de ejecutar el primer script. Los scripts ven elementos que van detrás de ellos. (`document.write` escribe en su sitio desde el 1331.)
   - Falta `navigator.serviceWorker`, y hay webs que lo usan sin preguntar: GeoGebra se queda a medias y Squoosh da error.
   - La memoria de JavaScript llega a 427 MB en El Corte Inglés y a 303 en la BBC, donde Chrome usa 46.
6. **De 101 webs abiertas en SOMA y en Chrome**, 73 salen con el mismo número de elementos (±30 %) y 17 no se pueden comparar (9 piden demostrar que se es una persona, 8 no cargaron en Chrome). Tres salen incompletas en SOMA también al repetirlas: vscode.dev, GeoGebra y diagrams.net. SOMA da algún error de JavaScript en 31; Chrome, en 15.
7. **La norma de JavaScript**: de 21.617 pruebas oficiales ejecutadas (la mitad de test262), SOMA pasa el 66,5 %. Una cuarta parte de los fallos es que acepta programas mal escritos, que a las webs no les afecta.

El orden que propongo está en el apartado 4 (JavaScript) y en el 6 (lo demás).

## 2. Cómo usar este documento en otra conversación

Adjunta este archivo y el `.zip`, y pega el mensaje de `docs/EMPEZAR_SESION.md` con esta última línea:

```
Lo que quiero ahora: sigue el plan del documento adjunto (NAVEGADOR_JS_Y_MEJORAS.md) por el paso <A1, B1, C0...>.
En el primer parche, mete el documento en docs/ y las herramientas del zip en tools/banco_web/.
```

Reglas para quien lo siga (además de las de `CLAUDE.md`):

- **Un paso, un parche.** Cada paso de los apartados 4 y 6 dice qué medir antes y después y con qué se da por bueno. Sin la medida de antes no se empieza.
- **Lo primero es la etapa A** (red de seguridad). Sin ella, un intérprete nuevo puede romper webs sin que ninguna prueba lo diga.
- **El intérprete de árbol no se borra.** Lo que el compilador no sepa hacer sigue yendo por él. Así cada parche es pequeño y se puede apagar lo nuevo con un interruptor.
- **Permisos.** Los de archivos protegidos se dieron por sesión: hay que volver a pedirlos. El JavaScript está en `src/apps/web_js_*.c`, que no son protegidos; `web_page.c` y `websvc.c` sí.
- **Las webs que piden demostrar que se es una persona no se prueban con herramientas ni se rodean.** La lista está en `docs/NAVEGADOR_SIGUE.md`; en este informe han salido además AP News, npm, Lichess, Chess.com, Canva, Medium, FlightRadar24 y MarineTraffic.
- **Las grabaciones de webs y test262 no van al repositorio.** Se bajan o se graban en cada máquina.
- **Antes de entregar una tanda:** `python3 tools/github_check.py` entero, `python3 tools/pruebas_rapidas.py --cambios`, `python3 tests/test_motor_web_959.py`, y `make ci-nucleo` si se toca el núcleo. En esta máquina `make ci-nucleo` falla en «media GUI» también con el 1300 (6 de 8 veces): no es de estos parches, pero conviene que el autor lo mire.

Preparar la máquina de la sesión, además de `tools/prepara_sesion.sh`:

```sh
sh tools/banco_web/motor.sh                     # build/banco/motor
ENTEROS=1 sh tools/banco_web/motor.sh           # build/banco_ent/motor: pinta como en el equipo
python3 tools/banco_web/velocidad.py graba      # las webs, en /tmp/velocidad
pip install playwright                          # Chrome está en /usr/bin/google-chrome
git clone --depth 1 https://github.com/tc39/test262 /tmp/test262
```

## 3. Dónde está hoy el JavaScript

### 3.1 Cómo es el motor

Está en `src/apps/web_js_*.c` (unas 16.000 líneas de C, muy densas) y unas 6.500 líneas de JavaScript propio, casi todas ejecutadas al crear cada documento (`web_js_prelude.h` y `web_js_*.js`).

| Pieza | Cómo es hoy | Dónde |
|---|---|---|
| Ejecución | Recorre el árbol del programa, una función de C por tipo de nodo (`EV[]` para expresiones, `EX[]` para sentencias). Nodos de 64 bytes | `web_js_run.c` |
| Valores | 16 bytes: una marca de tipo y un número de 64 bits o un puntero (`struct jv`). Todos los números son de coma flotante | `web_js_i.h` |
| Variables | En ámbitos (`struct scope`) con su nombre; cada identificador recuerda a cuántos ámbitos y en qué puesto está | `ident_get` |
| Propiedades | Formas compartidas (`struct jforma`) y una memoria por cada punto del programa (`ic_get`, `ic_busca`) | `web_js_run.c` |
| Llamadas | `eval_call` y dos caminos: `call_facil` (lo corriente) y `call_closure` | `web_js_run.c` |
| Excepciones | `setjmp` por cada `try` (`struct jtry`) | `web_js_run.c` |
| Generadores y `async` | Una pila de C por cada uno (de 512 KB a 4 MB; 32 de verdad, que se reparten). Solo en x86_64 | `web_js_co.c` |
| Memoria | Marcar y barrer, sin mover, mirando la pila de C por si hay punteros. Trozos de 64 KB por tamaño. Recoge cuando se ha reservado tanto como lo vivo | `web_js_gc.c` |
| Análisis | Las funciones se analizan la primera vez que se llaman, y lo analizado se suelta si no se usan | `web_js_perezoso.inc` |
| Límites | Cuenta pasos en cada nodo (`rt->steps`) para ceder y para cortar una tarea a los 30 s | `eval`, `exec` |

Ya tiene lo que un intérprete de árbol puede tener. `docs/PARCHE_1131_PASOS.md` lo dice: queda poco que rascar sin cambiar de forma.

### 3.2 En qué se va el tiempo en las webs

Dieciséis webs grabadas, ventana de 1900 x 940, los primeros 8 segundos (carga y lo que hace después). Porcentaje del tiempo de procesador del motor, en las doce que más trabajan:

| Web | JavaScript | intérprete | recolector | analizar | puente con la página | estilos | colocar y pintar |
|---|---|---|---|---|---|---|---|
| bbc.com | 81 | 58 | 12 | 7 | 1 | 3 | 6 |
| aemet.es | 76 | 62 | 7 | 1 | 1 | 1 | 8 |
| idealo.es | 68 | 54 | 8 | 3 | 1 | 8 | 9 |
| elcorteingles.es | 67 | 50 | 10 | 3 | 1 | 6 | 8 |
| youtube.com | 54 | 30 | 8 | 9 | 2 | 20 | 15 |
| marca.com | 35 | 14 | 10 | 4 | 3 | 16 | 27 |
| xataka.com | 29 | 11 | 7 | 9 | 1 | 24 | 28 |
| ikea.com | 28 | 18 | 5 | 2 | 1 | 25 | 26 |
| correos.es | 26 | 11 | 5 | 3 | 1 | 33 | 20 |
| rtve.es | 25 | 5 | 1 | 2 | 17 | 6 | 34 |
| elmundo.es | 21 | 8 | 4 | 7 | 1 | 6 | 44 |
| filmaffinity.com | 3 | 1 | 0 | 1 | 0 | 5 | 40 |

Las dieciséis juntas: intérprete 27,7 %, imágenes 12,7 %, colocar y pintar 21,5 %, estilos 10,9 %, memoria y copias del sistema 6,5 %, recolector 6,2 %, analizar JavaScript 3,4 %, biblioteca de JavaScript 2,1 %, puente con la página 2,0 %, red 2,1 %. **JavaScript en total, el 42 %.**

Tiempo de procesador hasta que la página avisa de que ha cargado (`velocidad.py mide`, máquina libre) y memoria de JavaScript:

| Web | ms hasta `load` | recogidas | memoria de JS |
|---|---|---|---|
| elcorteingles.es | 11.778 | 6 | 427 MB |
| bbc.com | 4.153 | 4 | 303 MB |
| aemet.es | 2.842 | 2 | 383 MB |
| marca.com | 2.206 | 2 | 150 MB |
| rtve.es | 1.838 | 0 | 51 MB |
| youtube.com | 1.434 | 2 | 181 MB |
| elmundo.es | 748 | 1 | 51 MB |

Las funciones del motor que más pesan en las cinco webs más cargadas (porcentaje de todo el tiempo):

| Función | % | Qué es |
|---|---|---|
| `eval_call` + `call_facil` + `eval_args` + `call_closure` | 12,0 | llamar a una función |
| `ic_get` + `ev_miembro` + `js_pos` + `eval_member_obj` | 10,5 | leer una propiedad |
| `ev_binaria` + `bin_op` + `cond` | 7,3 | cuentas y comparaciones |
| `gp_marca` + `js_gc_alloc` + `add_chunk` | 7,7 | recolector y reservar |
| `ref_put` + `eval_assign` | 3,7 | asignar |
| `pz_cierre` + `lex` | 2,2 | analizar |
| `js_intern_n` + `js_intern` | 1,6 | buscar nombres de propiedades |
| `new_scope` + `scope_add` | 1,2 | crear ámbitos |

Es un perfil plano: no hay una función culpable. Es lo que da recorrer un árbol.

**Qué JavaScript es el caro.** En El Corte Inglés, lo que más pesa es un script ofuscado de protección contra robots: una máquina de estados con `switch`, sumas y desplazamientos de enteros de 32 bits y propiedades leídas con `this["JKB"]`. Es interpretación pura, justo donde un intérprete de instrucciones gana más. No se ha tocado ni se va a rodear: solo importa que el motor lo ejecute deprisa.

### 3.3 El intérprete frente al de Chrome

`tools/banco_web/ritmo.html` (20 pruebas) y `paginas/ritmo2.html` del zip (26 más; las seis que tocan la página o JSON están también sueltas en `ritmo_dom.html`). Milisegundos por vuelta; «sin JIT» es Chrome con `--js-flags=--jitless`, que solo interpreta instrucciones, y es la comparación justa para un intérprete.

| Prueba | SOMA | Chrome sin JIT | Chrome | veces sin JIT |
|---|---|---|---|---|
| `fib(20)` (llamadas) | 1,41 | 0,72 | 0,24 | 2,0 |
| bucle de 100.000 con cuentas | 5,22 | 2,03 | 0,07 | 2,6 |
| leer y escribir propiedades | 4,75 | 2,01 | 0,06 | 2,4 |
| crear 10.000 cierres y llamarlos | 4,54 | 1,45 | 0,18 | 3,1 |
| `switch` de 5 casos | 3,57 | 1,28 | 0,06 | 2,8 |
| `switch` de 40 casos en un `while` | 4,07 | 1,44 | 0,06 | 2,8 |
| clases con `super` y `get` | 3,06 | 1,08 | 0,27 | 2,8 |
| `try` dentro de un bucle | 0,98 | 0,36 | 0,01 | 2,7 |
| `apply`, `arguments` y `...` | 6,80 | 1,94 | 0,08 | 3,5 |
| `Object.keys`, `for-in`, `hasOwnProperty` | 5,77 | 1,56 | 0,14 | 3,7 |
| generador con `for-of` | 1,49 | 0,50 | 0,08 | 3,0 |
| crear y soltar objetos pequeños | 13,39 | 5,80 | 0,05 | 2,3 |
| enteros de 32 bits (una función resumen) | 4,86 | 3,13 | 0,04 | 1,6 |
| `JSON.stringify` de 1000 objetos | 2,02 | 0,25 | 0,15 | 8,0 |
| `JSON.parse` de lo mismo | 0,61 | 0,17 | 0,34 | 3,5 |
| `new Function` con 2 KB de texto | 0,15 | 0,01 | 0,01 | 13,8 |
| crear 300 elementos, clases y medir | 3,5-5,9 | 1,6-1,8 | 1,7-2,7 | 2,0-3,3 |
| `innerHTML` de 400 párrafos y `querySelectorAll` | 1,0-1,3 | 0,5-0,7 | 0,5 | unas 2 |
| `Map` de 10.000 claves | 3,63 | 2,90 | 1,20 | 1,3 |
| expresiones regulares | 2,14 | 2,49 | 1,60 | 0,9 |
| lanzar y coger excepciones | 0,61 | 0,98 | 1,11 | 0,6 |

**Media geométrica: 2,1 veces más lento que Chrome sin JIT** en las dos tandas (las 20 de `ritmo.html` y las 21 de `ritmo2.html` que no tocan la página ni JSON), y 16,5 y 21 veces más lento que Chrome con todo. Las expresiones regulares y las excepciones ya van igual o mejor.

### 3.4 SOMA y Chrome en las mismas webs

Catorce webs en vivo, una detrás de otra con la máquina libre, unos 13 segundos cada una. De SOMA, el tiempo de procesador de todo el motor (red, imágenes y dibujo incluidos). De Chrome, el tiempo de tareas de su hilo principal, que no cuenta sus otros hilos ni procesos. Segundos:

| Web | SOMA, todo | Chrome, hilo principal | de eso, scripts | scripts que ejecuta cada uno |
|---|---|---|---|---|
| twitch.tv | 10,59 | 5,00 | 3,04 | 125 / 127 |
| bbc.com | 8,31 | 5,63 | 3,09 | 108 / 112 |
| microsoft.com | 6,97 | 4,67 | 2,04 | 194 / 198 |
| deepl.com | 5,24 | 3,23 | 1,21 | 195 / 188 |
| ikea.com | 4,70 | 4,58 | 0,52 | 87 / 87 |
| youtube.com | 3,99 | 2,51 | 1,26 | 46 / 50 |
| aemet.es | 3,45 | 1,61 | 0,96 | 18 / 18 |
| theguardian.com | 1,27 | 1,12 | 0,10 | 20 / 20 |
| marca.com | 3,33 | 3,26 | 1,30 | 89 / 111 |
| elmundo.es | 2,13 | 5,25 | 2,27 | 83 / 126 |
| xataka.com | 3,54 | 14,37 | 4,79 | 57 / 94 |
| elconfidencial.com | 5,19 | 7,23 | 2,85 | 80 / 120 |
| lavanguardia.com | 2,51 | 3,47 | 1,09 | 90 / 130 |
| rtve.es | 2,30 | 2,25 | 0,61 | 32 / 74 |

En las que ejecutan los mismos scripts, **SOMA gasta entre 1,0 y 2,2 veces lo que el hilo principal de Chrome**. Donde Chrome sale peor (El Mundo, Xataka, El Confidencial) es porque carga muchos más anuncios. La comparación favorece algo a Chrome, porque de él no se cuentan los hilos de red, de imágenes ni de dibujo.

La memoria de JavaScript de Chrome en esas webs va de 14 a 96 MB. La de SOMA al acabar de cargar (apartado 3.2) va de 51 a 427 MB: igual en El Mundo, tres veces más en Marca y entre cuatro y seis veces más en YouTube, AEMET y la BBC. La cifra de SOMA cuenta también lo que aún no ha recogido.

### 3.5 Arrancar el JavaScript de un documento

Una página vacía cuesta **entre 32 y 50 ms de procesador y 12 MB**, con o sin scripts. Más del 80 % es el motor de JavaScript con el código propio del navegador: ejecutarlo (35 %), analizarlo (27 %) y el recolector (14 %); otro 13 % es memoria del sistema. Lo paga cada documento, también cada marco: una página con diez marcos vacíos cuesta 300 ms en vez de 33, unos 27 ms por marco (`paginas/marcos10js.html`). El Mundo tiene entre 6 y 12 marcos.

### 3.6 La norma: test262

La mitad del conjunto oficial (una prueba sí y otra no), sin `Temporal`, sin `intl402`, sin módulos y sin las que piden el objeto `$262`. Con `jsrun` compilado para Linux.

- **Pasan 14.376 de 21.617: el 66,5 %.** Lenguaje, 66,1 %; biblioteca, 68,3 %; anexo B (lo antiguo de la web), 41,6 %.
- De los 7.241 fallos:

| Causa | Fallos | Importa a las webs |
|---|---|---|
| El resultado no es el que pide la norma | 4.177 (58 %) | sí, según el caso |
| Acepta un programa mal escrito en vez de dar error de sintaxis | 1.671 (23 %) | casi nunca |
| No analiza un programa correcto | 456 (6 %) | sí |
| No analiza nombres privados con escapes o letras raras (`#\u{6F}`, `#℘`) | 438 (6 %) | no: es un solo fallo del lector |
| Del arnés (piden `$262` o importar archivos) | 253 (3,5 %) | no cuentan |
| Falta la función o el objeto | 193 (2,7 %) | algunas |
| Se queda sin tiempo, sin memoria o sin pila | 53 (0,7 %) | — |

- Donde más falla lo que sí importa: campos de clase (`class-fields-private` pasa el 25 %, `class-fields-public` el 41 %), `TypedArray` (57 %), `BigInt` (47 %), `Proxy` y `Reflect` (47-49 %), `Symbol.species` (38 %), `Promise.allSettled` y `Promise.any` (20-25 %), `eval` directo (41 %), `for-in` (38 %), `ArrayBuffer` que cambia de tamaño (25 %).
- Faltan: modificadores de expresiones regulares (`(?i:a)`), `using`, `Float16Array`, `Math.f16round`, `Iterator.zip`, `ShadowRealm`.

La lista de las que pasan está en `resultados/t262_pasan_1309.txt`: es la referencia para que ningún parche rompa lo que ya va.

### 3.7 Qué se puede ganar

- En las webs pesadas el intérprete es entre el 50 y el 62 % del tiempo. Si va el doble de rápido, la web entera va entre un 25 y un 31 % más rápida. Es el mayor ahorro que hay a la vista.
- El recolector (7-12 %) baja solo si se crea menos basura; un intérprete de instrucciones ya crea menos, porque las variables que nadie captura dejan de vivir en ámbitos.
- Un compilador a código de máquina daría más en bucles, pero al cargar una web casi todo el código se ejecuta pocas veces. Chrome mismo pasa ahí la mayor parte del tiempo interpretando. Por eso el objetivo es su intérprete, no su compilador.

## 4. El plan de JavaScript

Cuatro etapas. Dentro de cada una, los pasos van por lo que dan frente a lo que cuestan.

### Etapa A. Red de seguridad y medidores (antes de tocar el intérprete)

**A1. test262 como prueba.** Meter `t262_corre.py` y `t262_resumen.py` en `tools/banco_web/` y la lista de las que pasan en `tests/`. Regla: tras cada parche de JavaScript, ninguna de la lista puede dejar de pasar (`t262_resumen.py res.jsonl lista` sale con error si alguna falla). La mitad del conjunto tarda entre 25 y 30 minutos con un núcleo; para cada parche basta una de cada veinte (`t262_corre.py 0 20`), y la mitad entera una vez por tanda.
- Hecho cuando: el programa está en el repositorio, baja test262 si no está, y `CLAUDE.md` dice cuándo pasarlo.

**A2. Los medidores de este informe, en el repositorio.**
- `reparto_perfil.py`: el reparto del apartado 3.2 por web. Es `perfil.py` más una tabla de qué archivo es de qué cosa.
- `paginas/ritmo2.html` y `ritmo_dom.html` junto a `ritmo.html`, y `ritmo_chrome.py` para pasarlas por Chrome con y sin JIT.
- `vivo_una.py` y `vivo_resumen.py`: una web en SOMA y en Chrome, con errores, número de elementos y foto doble.
- `sonda.html` y `sonda_compara.py`: qué tiene Chrome y SOMA no.
- Hecho cuando: una sola orden da la tabla del 3.3 y otra la del 3.2, y `docs/NAVEGADOR_FLUIDEZ.md` las nombra.

**A3. Ejecutar todo de las dos maneras.** Cuando exista el intérprete nuevo (etapa C), una variable (`BANCO_JS=arbol|instrucciones|dos`) y una orden en SOMA (`navegador js arbol`). Con `dos`, cada función se ejecuta de las dos maneras en las pruebas que no tienen efectos (las de `fuzz_js_200.c` y test262) y se compara el resultado. El esqueleto del interruptor se puede meter ya en A, vacío.

### Etapa B. Lo barato que se nota ya y no se pierde al cambiar de intérprete

Cada uno es un parche pequeño. Ninguno depende de la etapa C.

| Paso | Qué | Por qué (medido) | Dónde | Hecho cuando |
|---|---|---|---|---|
| **B1** | Un trozo nuevo de memoria se reparte avanzando un puntero, sin enlazar antes todos sus bloques | `add_chunk` es el 2,4 % del tiempo en las webs pesadas y el 8 % del arranque: toca los 64 KB de cada trozo | `web_js_gc.c`, `add_chunk` y `js_gc_alloc` | `add_chunk` baja de 0,5 % en `reparto_perfil.py`; `test_web_js_gc_189` y `fuzz-js` bien |
| **B2** | `JSON.stringify` | 8 veces más lento que Chrome sin JIT; `JSON.parse`, 3,5 | `web_js_lib3.c` | las dos, a menos de 2 veces; bloque nuevo en `test_motor_web_959` con lo que da Chrome |
| **B3** | Arranque del JavaScript de cada documento | 32-50 ms y 12 MB por documento; unos 27 ms por marco | `web_js_api.c` y los `web_js_*.js` | menos de 15 ms y de 6 MB en `paginas/vacia.html` con `BANCO_MIDE=1` |
| **B4** | `Object.keys`, `for-in`, `hasOwnProperty` | 3,7 veces | `web_js_lib.c`, `exec_resto` | menos de 2 veces |
| **B5** | `apply`, `arguments` y `...` | 3,5 veces | `web_js_run.c` (`args_crea`, `eval_args`) | menos de 2 veces |
| **B6** | Crear elementos y ponerles clases desde JavaScript | entre 2 y 3,3 veces; en rtve.es el puente con la página es el 17 % | `web_js_dom.c` | menos de 1,5 veces |
| **B7** | Medir las pausas del recolector | No se sabe cuánto dura la peor. `BANCO_MIDE` da el total (`recogiendo N ms`) pero no la mayor | `web_js_gc.c`, `motor.c` | la peor pausa sale en `BANCO_MIDE` y en `navegador fluidez` |

Para **B3** hay tres caminos, de menos a más trabajo: (1) no ejecutar al arrancar lo que casi ninguna página usa (WebGL, cifrado, subtítulos, medios): definirlo la primera vez que se pida; (2) analizar el JavaScript propio una sola vez por proceso y compartir el árbol entre documentos, con las memorias de propiedades aparte; (3) con la etapa C hecha, guardar las instrucciones ya compiladas. Empezar por (1).

### Etapa C. Compilar cada función a instrucciones

Es el paso grande. Se entrega en trozos; en todos, lo que el compilador no sabe hacer sigue por el árbol.

**Decisiones de diseño que recomiendo** (y por qué, en este motor):

1. **Máquina de registros**, no de pila. Cada llamada tiene un marco de valores: parámetros, variables locales que nadie captura y temporales. Así una variable local es un puesto del marco y desaparece la búsqueda por ámbitos (`ident_get`, `new_scope`, `scope_add`).
2. **Las variables que captura un cierre siguen en `struct scope`**, como ahora (el motor ya sabe cuáles son: `capt`, `has_closure`, del parche 1028). Instrucciones aparte para leerlas y escribirlas.
3. **Se compila desde el árbol que ya hay**, la primera o la segunda vez que se llama a la función. El analizador no se toca. Después se puede soltar el árbol de esa función (ver C5).
4. **Instrucciones de tamaño fijo** (32 bits: operación y tres operandos) y una tabla de constantes por función. Reparto con `goto` calculado de gcc.
5. **Las memorias de propiedades pasan a una tabla por función** con lo mismo que hoy guardan los nodos (`m->p` y `m->num`), usando `ic_busca` tal cual.
6. **Excepciones con una tabla por función** (de qué instrucción a cuál vale cada `catch`). Un solo `setjmp` por entrada al bucle del intérprete, no uno por `try`.
7. **Llamar a otra función compilada no llama a C**: se apila un marco y el bucle sigue. Las funciones nativas que llaman a JavaScript (`map`, `forEach`, los eventos) vuelven a entrar en el bucle.
8. **Generadores y `async`**: el marco vive en memoria del recolector; `yield` y `await` guardan por dónde iban y vuelven. Las pilas de C de `web_js_co.c` quedan solo para lo que siga por el árbol.
9. **Contar pasos en los saltos hacia atrás y en las llamadas**, no en cada nodo. Ahí mismo se cede el turno y se corta la tarea larga.
10. **El recolector** mira la pila de marcos como mira hoy las pilas de las corrutinas. Como no mueve nada, no hacen falta mapas de punteros.
11. **Los números de línea** salen de una tabla (instrucción → línea) para `Error.stack` y `rt->cur_line`.
12. **`with` y `eval` directo se quedan en el árbol para siempre.** El motor ya marca esas funciones (`dinamico`, `has_with`).
13. **No cambiar a la vez la forma de los valores.** Los 16 bytes de `struct jv` se quedan en esta etapa. Mezclar los dos cambios hace imposible saber cuál rompe qué.

**Los trozos:**

| Paso | Qué entra | Con qué se da por bueno |
|---|---|---|
| **C0** | El compilador y el bucle para funciones sencillas: números, locales y parámetros, cuentas, comparaciones, `if`, `for`, `while`, `return`, leer y escribir propiedades e índices, llamar. Contador de cuántas llamadas van compiladas | `fib`, `bucle` y `prop` de `ritmo.html`, 1,6 veces más rápidas. Todas las pruebas bien de las dos maneras. El contador, en `BANCO_MIDE` |
| **C1** | Cierres y variables capturadas, `this`, `new`, métodos, literales de objeto y de lista, plantillas, `?:`, `&&`, `typeof`, `in`, `instanceof`, `delete` | más del 60 % de las llamadas de las cinco webs pesadas van compiladas |
| **C2** | `switch` (con tabla de saltos si los casos son enteros seguidos), `try`, `catch`, `finally`, `throw`, `for-in`, `for-of`, `break` y `continue` con etiqueta | `switch` y `trycatch` a menos de 1,5 veces de Chrome sin JIT |
| **C3** | `arguments`, valores por defecto, `...`, desestructurar; llamadas sin pasar por C | `args`, `cierre` y `apply` a menos de 1,5 veces |
| **C4** | Clases: campos, privados, `super`, `get` y `set`; `?.`; plantillas con etiqueta | `clase` a menos de 1,5 veces; más del 90 % de las llamadas, compiladas |
| **C5** | Generadores y `async` sobre marcos; soltar el árbol de lo compilado; tirar las instrucciones de lo que no se usa (como el 1123) | `generador` a menos de 1,5 veces; la memoria de JS de bbc.com baja al menos un 15 % |
| **C6** | Instrucciones fundidas para lo que más se repite, mirando qué parejas salen más en las webs grabadas (leer propiedad de un local, comparar y saltar, sumar uno) | media geométrica de las 41 pruebas a **1,2 veces o menos** de Chrome sin JIT |

**Lo que se espera al acabar la etapa:** el tiempo hasta `load` de bbc.com, aemet.es, idealo.es y elcorteingles.es baja entre un 20 y un 30 %. Si tras C2 no ha bajado al menos un 8 %, parar y volver a medir antes de seguir: querría decir que el coste está en otra parte.

**Riesgos y cómo se cubren:**

- *Que dé un resultado distinto del árbol.* A3 (ejecutar de las dos maneras), test262, `fuzz-js` con las dos, y `test_motor_web_959` entero con cada una.
- *El orden de evaluación y los efectos* (`a[i++] = f()`, `x += await y`). Es donde más se equivoca un compilador nuevo. Pruebas dirigidas en `tests/web/` con lo que da Chrome, antes de C1.
- *Los errores y su línea.* Hay pruebas que comparan `Error.stack`.
- *Tamaño.* Entre 2.500 y 4.000 líneas nuevas. `websvc` tiene un tope de código de 12 MiB que comprueba `tools/programas_mod.py`.
- *En aarch64* no hay corrutinas (`web_js_co.c` es solo de x86_64); el intérprete nuevo le daría generadores de verdad. No es el objetivo, pero no hay que romperlo.

### Etapa D. Después del intérprete de instrucciones

Por orden. Cada una se decide con medidas hechas tras la etapa C.

| Paso | Qué | Qué da | Coste |
|---|---|---|---|
| **D1** | Valores de 8 bytes en vez de 16 (los números tal cual, y lo demás escondido en los números que no existen) | Mitad de memoria en listas y objetos; entre un 10 y un 20 % más de velocidad | Alto: `v.t` y `v.u` se usan en todo el código. Primero un parche mecánico que los esconda tras macros, y luego el cambio |
| **D2** | Enteros de 32 bits con camino propio en sumas, índices y operaciones de bits | Lo que hace el script de El Corte Inglés; los índices de lista | Medio; más fácil con D1 |
| **D3** | Guardar en disco las instrucciones de los scripts grandes, por la huella de su texto | La segunda visita no analiza ni compila (3-9 % del tiempo, más en YouTube y Xataka) | Medio. Solo se lee lo que el propio SOMA escribió, con la huella y la versión del motor |
| **D4** | Analizar en otro núcleo los scripts que no bloquean (`async`, `defer`) | El análisis sale del hilo que atiende a la persona | Medio; los ayudantes del 1031 ya existen |
| **D5** | Recolector: barrer poco a poco; ajustar cuándo recoge con la peor pausa medida en B7 | Pausas más cortas | Medio |
| **D6** | Compilar a código de máquina lo que más se repite (una plantilla por instrucción, solo x86_64) | Entre 1,5 y 3 veces en bucles | Alto, y **necesita que el núcleo deje al proceso del navegador tener memoria ejecutable**, que hoy no tiene. Es una decisión de seguridad del autor |

**Lo que no recomiendo:** un compilador que optimice (como el de Chrome) ni un recolector que mueva objetos. El primero son años de trabajo; el segundo obligaría a reescribir cada función de C que guarda un puntero.

**D6 solo merece la pena** si, acabada la etapa C, más del 30 % del tiempo de las webs pesadas sigue en unas pocas funciones que dan muchas vueltas. Con los datos de hoy es probable en El Corte Inglés e Idealo (el script contra robots) y en juegos y editores; no en periódicos.

## 5. Lo que ha salido al comparar con Chrome

### 5.1 Ciento una webs en vivo

`vivo_una.py` abre cada web en el motor de SOMA y en Chrome sin ventana, a 1280 x 800, y apunta errores, número de elementos, texto, imágenes y una foto doble.

| Resultado | Webs |
|---|---|
| Mismo número de elementos (±30 %) | 73 |
| Piden demostrar que se es una persona (no se comparan ni se rodean) | 9 |
| No cargaron en Chrome sin ventana (en SOMA sí) | 8: CNN, Idealo, Wallapop, El Corte Inglés, Correos, DGT, WordReference, Observable |
| SOMA recibe una página con más elementos | 4: Spotify, DuckDuckGo, Bing, Airbnb |
| SOMA con menos elementos | 7 en la primera pasada: Alsa, vscode.dev, Twitch, GeoGebra, JustWatch, TikTok, diagrams.net |

Repetidas esas siete con la máquina libre, **quedan tres incompletas de verdad: vscode.dev, GeoGebra y diagrams.net.** Twitch y TikTok salieron iguales o con más elementos que Chrome; Alsa enseña una comprobación contra robots en los dos; JustWatch no se pudo repetir, porque esa vez fue Chrome quien recibió la comprobación (`resultados/vivo_8_webs_repetidas.jsonl`).

Las fotos de las que más diferían (Genbeta, El Español, Público, Expansión) son iguales por debajo: SOMA enseña el aviso de cookies y Chrome sin ventana enseña una oferta de suscripción. No es un fallo de dibujo.

**Las incompletas y otras con error, para investigar una a una** (orden: `python3 vivo_una.py URL`; el método de `docs/NAVEGADOR_SIGUE.md`: reducirlo a diez líneas y guardarlas en `tests/web/`):

| Web | Qué pasa en SOMA | Pista |
|---|---|---|
| vscode.dev | 34 elementos de 736. `Function.prototype.call llamado sobre algo que no es una funcion`, en un módulo | fallo del motor o de los módulos |
| flightradar24.com (mapa de Google) | `Function.prototype.apply llamado sobre algo que no es una funcion` en `maps-api-v3/.../main.js`; el mapa cae al modo antiguo | afecta a toda web con un mapa de Google |
| twitch.tv | `No se puede volver a definir la propiedad 'name'`, dentro de su SDK. La página sale completa | algún objeto tiene `name` sin poder cambiarse y en Chrome sí se puede. Con funciones corrientes no se repite (`paginas/casos_motor.js`): mirar funciones nativas y objetos de la página |
| codesandbox.io | `No se puede acceder a 'p' antes de su inicializacion`, en un trozo de Next.js | orden de las declaraciones; ver también 5.3 |
| geogebra.org, squoosh.app | `leyendo 'register'` y `leyendo 'ready'` de `undefined` | falta `navigator.serviceWorker` |
| notion.com, deepl.com | error 418 de React: el texto que pinta el servidor no coincide con el que calcula la página | fechas o números con otro formato, o texto que el analizador de HTML junta de otra manera |
| justwatch.com | lo mismo, en Vue (`Hydration completed but contains mismatches`); 1364 elementos de 1776 en la primera pasada | igual |
| hipertextual.com, nasa.gov | `jQuery no esta definido` | un script se ejecuta antes que jQuery, o jQuery no llegó |
| elconfidencial.com | su propio código se queja de que un valor que debía ser un número es el texto `'1798577782189'` | alguna función del navegador devuelve una fecha como texto |
| dropbox.com, eldiario.es, pinterest.es | `Illegal state: try to send message before message channel set up` | una misma biblioteca en las tres; `MessageChannel` o `postMessage` |
| diagrams.net | sin errores, pero 105 letras de 934: la aplicación no acaba de montarse | sin pista |
| css-tricks.com | `Highlight no esta definido` | falta la API de resaltado |
| microsoft.com | `ReimagineDynamicSearchResultTelemetry no esta definido` | orden de scripts, como jQuery |
| edition.cnn.com | `tiempo de ejecucion del script excedido` tras 21 s de procesador | un script que no acaba; Chrome no la cargó y no hay con qué comparar |
| alsa.es | 10 elementos y sin título | comprobación contra robots (al repetir, Chrome recibió lo mismo): abrirla a mano, no rodearla |

### 5.2 Fallos del motor encontrados de paso

1. **Tope de 60.000 nodos por documento** (`web_html.c`, líneas 177 y 767). Al llegar, `document.createElement` devuelve `null` y el analizador deja de leer la página. Dentro de una misma tarea los nodos que se tiran no se recuperan, ni aunque el recolector pase: crear 60.000 elementos sin guardarlos ya lo alcanza (`paginas/nodos_60000.html`). Una prueba de velocidad corriente se rompió por esto. Afecta a páginas muy largas y a aplicaciones que llevan mucho rato abiertas.
2. **El analizador de HTML no se para en los scripts** (`paginas/analizador_scripts.html`, por archivo y por HTTP). Un script de la cabecera ve `document.body` y los elementos que vienen después; en Chrome, no. Y lo que escribe `document.write` no queda justo detrás del script. Puede cambiar lo que hacen los scripts que miran qué hay ya en la página, y coloca mal los anuncios y piezas antiguas que escriben con `document.write`.
3. **Los mensajes de error están en castellano** (`No se pueden leer propiedades de null`). El tipo del error es el correcto, pero hay bibliotecas y servicios de errores que miran el texto en inglés.
4. **`let`, `const` y `class` de un `eval` indirecto se quedan como globales** (`paginas/evalet.html`). En Chrome no salen del `eval`.
5. **Un parámetro por defecto puede leer otro que va después** (`function f(a = b, b = 2)`): da `undefined` en vez de error.
6. **`SharedArrayBuffer` está siempre a la vista.** Chrome lo esconde salvo en páginas aisladas, por seguridad. Una web puede tomar el camino de varios hilos creyendo que lo están.
7. **`CSS.supports('selector(&)')` dice que no**, aunque el anidado de CSS funciona. Las hojas que preguntan antes de usarlo se quedan con la versión sin anidar.
8. **`this` en una función sin modo estricto llamada con un número** es el número y no un objeto; el valor de un `for` o un `try` evaluado con `eval` es `undefined`. Menores.

### 5.3 Lo que tiene Chrome y SOMA no

`sonda.html` pregunta por 1.328 cosas en los dos.

- **Objetos globales: 263 de 329 (80 %).** Faltan sobre todo piezas enteras: `ServiceWorker`, WebRTC (`RTCPeerConnection`), `MediaStream` y `MediaRecorder`, XPath (`document.evaluate`), la API de navegación (`navigation`), voz (`speechSynthesis`), `URLPattern`, `SharedWorker`, `trustedTypes`, `ViewTransition`, `Highlight`, los tipos de CSS (`CSSUnitValue`), los descodificadores de vídeo de WebCodecs, credenciales y pagos, `Temporal`.
- **Propiedades y métodos: 528 de 584 (90 %).** Faltan `navigator.serviceWorker`, `navigator.userAgentData`, `navigator.credentials`, `document.evaluate`, `CSS.registerProperty`, `performance.memory`, `KeyboardEvent.getModifierState`, `Event.composed`, `HTMLScriptElement.supports`, `Element.computedStyleMap`.
- **CSS: 155 de 217 (71 %).** Faltan, por lo que se usan:
  - `color-scheme` (modo oscuro), `::first-letter` y `::first-line`, `@scope`, `overscroll-behavior`, `touch-action`, `zoom`, `content-visibility`.
  - Texto: `direction` y `unicode-bidi` (árabe y hebreo), `writing-mode`, `hyphens`, `word-spacing`, `tab-size`, `text-emphasis`, `text-align-last`.
  - Lo nuevo: animaciones ligadas al desplazamiento (`animation-timeline`), anclas (`anchor-name`), transiciones de vista, `interpolate-size`.
  - Otros: `shape-outside`, `transform-style: preserve-3d`, `offset-path`, `image-rendering: pixelated`, `column-span`, `box-decoration-break`.
- **Vídeo y sonido:** `MediaSource` no admite VP9, AV1, Opus ni MP3; solo H.264 y AAC. YouTube da entonces menos calidades. Tampoco hay AV1 suelto.
- **Imágenes:** falta WebGPU; `canvas.toDataURL('image/webp')` no da WebP. AVIF y la orientación de las fotos ya estaban apuntados.
- **Lenguaje:** `(?i:a)` en expresiones regulares y `using`.

Lo de la sonda dice que algo existe, no que funcione bien.

## 6. Otros puntos de mejora, por orden

Lo que dan frente a lo que cuestan. Los de JavaScript están en el apartado 4.

| N.º | Qué | Por qué | Coste |
|---|---|---|---|
| **1** | **Hecho en el 1315** (salvo recuperar nodos dentro de una tarea). Quitar el tope de 60.000 nodos (que dependa de la memoria) y recuperar los nodos tirados también dentro de una tarea | Rompe páginas sin avisar (5.2, punto 1) | Bajo o medio. Mirar `web_mem.inc` (parche 980) |
| **2** **Hecho en el 1316**. | `navigator.serviceWorker` de mentira: existe, `register()` devuelve una promesa rechazada como en una página sin permiso, `ready` no se cumple | GeoGebra se queda a medias y Squoosh da error | Bajo |
| **3** **Hecho en el 1316** (falta JustWatch). | Investigar los errores de mezcla de React y Vue (Notion, DeepL, JustWatch) | Son los dos armazones más usados. Empezar comparando `Intl` y `toLocaleString` con Chrome en 200 casos | Medio |
| **4** **Hecho en el 1316** y los puertos en el [1322](PARCHE_1322_PUERTOS.md) (falta diagrams.net). | Los fallos sueltos del 5.1: Google Maps, vscode.dev, Twitch, CodeSandbox, el orden de jQuery | Cada uno puede ser una línea, y Google Maps está en miles de webs | Bajo cada uno |
| **5** | *`document.write`, hecho en el 1331; lo demás no: en 10 de 16 webs grabadas hay scripts que ven algo antes de tiempo, pero ninguna falla por ello, y pararse retrasaría la primera pintura.* Que el analizador de HTML se pare en cada script, y `document.write` en su sitio | Fidelidad con Chrome (5.2, punto 2) | Medio o alto, y con riesgo: cambia el orden de carga de todas las webs. Medir antes cuántas de las 101 cambian |
| **6** | Memoria de JavaScript | Cinco veces la de Chrome. Llega con C5 (soltar el árbol) y D1 (valores de 8 bytes) | Va en el plan |
| **7** | **Empezado en el 1317** (un 16 % menos en JPEG; a tamaño reducido necesita `web_page.c`, protegido). Imágenes: 12,7 % del tiempo en general y más del 40 % en Filmaffinity (WebP y JPEG) | Descodificar al tamaño al que se van a ver, repartir entre núcleos, SSE2 | Medio |
| **8** | Estilos: 10,9 % en general; 33 % en Correos, 25 % en IKEA, 24 % en Xataka | Perfil con `reparto_perfil.py` en esas tres antes de decidir | Medio |
| **9** | Volcar la imagen a la pantalla sin cortes | Al desplazarse deprisa puede verse un corte horizontal | **Necesita el T480s** |
| **10** | Mensajes de error en inglés hacia la página (y en castellano para la persona) | Compatibilidad (5.2, punto 3) | Bajo, pero cambia textos que comprueban muchas pruebas. Decisión del autor |
| **11** | **Hecho casi todo en el [1319](PARCHE_1319_CSS.md)**; faltan `writing-mode` vertical y `zoom`. CSS que falta, por este orden: `color-scheme`, `::first-letter`, `CSS.supports('selector(&)')`, `@scope`, `overscroll-behavior`, `content-visibility` | Lo que más webs usan de lo que falta | Bajo cada uno |
| **12** | Seguridad: ver la lista de abajo | | Medio |
| **13** | VP9 y Opus en `MediaSource` | Más calidades en YouTube | Alto (descodificadores) |
| **14** | **Empezado en el [1314](PARCHE_1314_INSTRUCCIONES.md) y el [1318](PARCHE_1318_NORMA.md)** (72,8 %; quedan sobre todo los errores de sintaxis que se deben dar al leer). La norma: nombres privados con escapes (438 pruebas, un fallo), campos de clase, `TypedArray`, `Promise.allSettled` y `any` | Con A1 hecho, cada grupo es un parche pequeño | Bajo cada uno |
| **15** | Lo que quedó de la fluidez: fondos fijos al desplazarse, SSE2 y AVX2 para mover puntos, repartir entre núcleos | `docs/NAVEGADOR_FLUIDEZ.md` | Medio |

**Seguridad y privacidad.** He buscado en el código y esto es lo que no he encontrado; hay que confirmarlo con una página de prueba antes de darlo por cierto:

- `Content-Security-Policy` solo se mira para saber si una página se puede meter en un marco (`frame-ancestors`, en `web_marcos.inc`). Lo demás (qué scripts puede ejecutar la página) no se aplica. No rompe webs, pero quita una defensa que la web cree tener.
- `Referrer-Policy`: no aparece. Si no se aplica, SOMA manda a otros sitios la dirección completa de la página de la que se viene.
- `X-Content-Type-Options: nosniff` y `Strict-Transport-Security`: no aparecen fuera de la tabla de cabeceras.
- Leer un lienzo que tiene imágenes de otro sitio (ya apuntado en `NAVEGADOR_SIGUE.md`) y `SharedArrayBuffer` a la vista (5.2, punto 6).

**Sin comprobar en este informe:** nada se ha probado en el T480s; las medidas son del motor compilado para Linux en la máquina de la sesión. La velocidad e inercia del trackpad del 1304 y el corte al desplazarse siguen pendientes de que el autor los mire.

## 7. Decisiones que son del autor

1. **Si se hace la etapa C.** Es el trabajo más largo que ha tenido el navegador. La alternativa es quedarse en la etapa B, que da quizá un 5 %.
2. **Si algún día se quiere D6** (código de máquina): hay que dejar que el proceso del navegador tenga memoria ejecutable.
3. **El nombre con que se presenta SOMA**: decidido y hecho en el 1324, con `navigator.userAgentData`.
4. **Los mensajes de error**: en inglés en las páginas web, en castellano en lo de SOMA (1324).
5. **Si test262 entra como herramienta**: baja 277 MB de GitHub la primera vez.
6. **El analizador de HTML** (punto 5 del apartado 6): es el cambio con más riesgo de esta lista.

## 8. Cómo se ha medido

Todo en la máquina de la sesión (2 núcleos), con el motor del parche 1309 compilado con `tools/banco_web/motor.sh`, Chrome 159 sin ventana y Node 22.

| Medida | Orden |
|---|---|
| Reparto por web (3.2) | `python3 reparto_perfil.py [web]`, con las webs grabadas en `/tmp/velocidad` y `BANCO_VENTANA=1`. Cada muestra son unos 4 ms: valen los porcentajes, no los totales |
| Tiempo hasta `load` y memoria (3.2) | `python3 tools/banco_web/velocidad.py mide 1` |
| Qué scripts de la página pesan | `BANCO_PERFIL=/tmp/p BANCO_PERFIL_JS=/tmp/pj build/banco/motor URL -t 30000 -q; python3 tools/banco_web/perfil_js.py /tmp/pj` |
| Pruebas de velocidad (3.3) | `build/banco/motor ritmo.html -t 100 -q -e "R.join(String.fromCharCode(10))"`; en Chrome, `python3 ritmo_chrome.py ritmo.html [--js-flags=--jitless]`. Las de `ritmo_dom.html`, de una en una (`?0` a `?5`): juntas se topan con los 60.000 nodos |
| SOMA y Chrome en vivo (3.4 y 5.1) | `python3 vivo_una.py URL` (deja una línea en `res.jsonl` y `*_dos.png`); `xargs -P 2 -n 1 python3 vivo_una.py < webs.txt`; `python3 vivo_resumen.py res.jsonl`. Para tiempos, de una en una y con la máquina libre |
| Arranque (3.5) | `BANCO_MIDE=1 build/banco/motor paginas/vacia.html -q -t 50` |
| test262 (3.6) | `tests/jsrun_host_274/run.sh` enseña cómo compilar `jsrun` para Linux; `python3 t262_corre.py 0 2` y `python3 t262_resumen.py res0.jsonl` |
| Lo que falta (5.3) | `sonda_compara.py` (lleva las órdenes dentro) |

Avisos sobre las cifras:

- Las del 3.3 y 3.4 cambian un 10 o un 20 % de una pasada a otra. Las del 3.4, además, dependen de los anuncios que sirva cada web ese día.
- La primera pasada de las 101 webs se hizo con dos a la vez y test262 corriendo: de ella valen los errores y los recuentos, no los tiempos.
- test262 se pasó con `jsrun`, que usa números por software; el navegador usa los del procesador. Para la norma da igual.
- La búsqueda de cabeceras de seguridad es una búsqueda de texto en el código, no una prueba.
