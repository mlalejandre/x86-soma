# Parche 523 — La rueda responde aunque la página esté trabajando; Vue y marked funcionan

<!-- SOMA_523_NAVEGADOR -->

Primer parche del plan de `docs/NAVEGADOR_ANALISIS_523.md` (el análisis frente a Chrome).

## 1. La rueda ya no espera a que acabe el script

**El fallo.** El motor web corre en su propio proceso (ring 3) y solo atendía las órdenes del escritorio entre un trabajo y el
siguiente. Si la página estaba ejecutando un script, analizando una hoja de estilo enorme o decodificando fotos, desplazar la
página esperaba a que terminase: segundos en una portada pesada. Medido en una portada de prueba con cabecera pegajosa y 2 s de
script cada 2,3 s (como un periódico con anuncios): **1,7 s de media** hasta que la vista se pintaba, la peor 2 s.

**El arreglo** (como el compositor de Chrome, que desplaza aunque el hilo principal esté ocupado):
- `src/user/websvc.c`: cada 30 ms, en mitad de cualquier trabajo largo (los puntos donde el motor ya cedía la CPU), se pregunta
  al núcleo si el usuario desplazó la página. Si es así, se aplica y se pinta y publica el fotograma al momento, con la
  maquetación que hay, por una pila propia de 512 KiB (el trabajo puede ir por la pila del intérprete de JavaScript). No se pinta
  si la maquetación se está rehaciendo o es de otro documento: entonces el desplazamiento queda aplicado y el fotograma llega en
  cuanto acabe.
- `src/arch/x86_64/web_r3.c`: la llamada `SYS_WEB_WAIT(-2)` entrega solo un desplazamiento (el último, si hay varios), aunque
  tenga delante movimientos del ratón, que se quedan en la cola en su orden. Cualquier otra orden espera, como siempre.
- `navegador medidas`: cuánto tardó la vista en pintarse tras cada desplazamiento (media, peor, de 250 ms o más).
- `navegador rapido off|on`: vuelve al comportamiento anterior (para comparar).

| Portada de prueba (`pesado2.html`), 10 pasos de rueda | antes | después |
|---|---|---|
| Hasta que se pinta la vista, media | 1675 ms | 290 ms |
| La peor | 1958 ms | 345 ms |

Lo que queda (~290 ms) es repintar la página entera en cada paso por culpa de la cabecera pegajosa: es el punto 3 del plan
(parche 525).

## 2. Dos fallos del analizador de JavaScript

Pasando 98 bibliotecas reales de npm por el analizador salieron dos:
- **`/` tras el `)` de `if`/`for`/`while`/`with` es una expresión regular**, no una división: `for(const e of s)/^ *-+: *$/.test(e)`.
  Por eso **marked** (Markdown) no cargaba.
- **Dentro de `${...}` en una plantilla hay código**: comentarios y expresiones regulares cuyas comillas no abren cadenas
  (`${e.replace(/"/g,"&quot;")}`). Por eso **Vue 3** no cargaba («Vue no está definido»).

Ahora Vue 3 (plantillas, `v-for`, `v-model`, `@click`, `v-if`) y marked funcionan como en Chrome.

## Banco de pruebas

`tools/banco_web/`: servidor, sondas y páginas por biblioteca (ver `docs/NAVEGADOR_ANALISIS_523.md`). Las bibliotecas no van en el
repositorio: `prepara.sh` las baja de npm.

## Pruebas

| Prueba | Resultado |
|---|---|
| Medida anterior en QEMU (`navegador rapido off` / `on`, misma página, misma secuencia) | 1675 → 290 ms |
| Banco en QEMU tras el parche: React, Vue, Preact, jQuery, Bootstrap, Bulma, marked/lodash/dayjs | todo bien (antes fallaban Vue y marked); siguen fallando Alpine y Chart.js (plan) |
| Desplazar durante la carga de las 9 páginas del banco | sin caídas del proceso del navegador |
| `jsrun_host_274` (+5 casos: regex tras for-of e if, división tras `)`, regex y división en plantillas) | 38 casos OK |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, jsrun): 51 bien, ninguna falla |

No probado en el ThinkPad.
