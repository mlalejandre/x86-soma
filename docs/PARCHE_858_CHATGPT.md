# Parche 858 — ChatGPT arranca

Marcador: `SOMA_858_CHATGPT`.

chatgpt.com es una aplicación React 19 con React Router, unos 40 módulos ES (unos 20 MiB), webpack/rspack, zod 4, core-js,
CSS por trozos y un worker de módulo. Con la página y los módulos reales, ejecutados en el anfitrión con el motor de SOMA, se
fueron arreglando uno tras otro los fallos que la paraban. Al final pinta su página de entrada («Log in or sign up», «Continue
with Google»…) sin errores en la consola.

## Motor de JavaScript

1. **«/» tras un «}» de bloque o tras «of» es una expresión regular.** `try{…}catch{return null}/^\/library…/u.test(p)` y
   `for(let x of/re/.test(s)?a:b)` daban «token inesperado». Ahora, donde se espera una expresión, el analizador vuelve a leer
   «/» como regex, igual que ya hacía tras la cabecera de `if`/`for`/`while` (523).
2. **Un «?.» cortado dentro de una función ya no corta la expresión de quien la llamó.** La marca de cortocircuito seguía puesta
   al volver: en zod, `x.loose().extend(y)` daba `undefined` (el `params?.parent` de `clone()`), y así todos los esquemas
   `.loose()/.strict()/.catchall()` encadenados. Se borra al volver de cada llamada y de cada `new`.
3. **`Object.defineProperty` sobre una propiedad que ya existe conserva `enumerable` y `configurable` si no se indican**,
   también al pasar de dato a accesor y al revés. zod 4 cambia así el `shape` de sus objetos; antes quedaba no enumerable y
   `{...def}` lo perdía. Si solo se cambian atributos de un accesor, sus get/set se conservan.
4. **`Object(símbolo)` es un envoltorio de Symbol** (`instanceof Symbol`). Antes era un envoltorio de String: core-js creía que no
   había símbolos nativos y ponía los suyos (cadenas), y `URLSearchParams` y demás dejaban de ser iterables con `for…of`.
5. **`BigInt64Array`, `BigUint64Array`** y `DataView.get/setBig(U)Int64`, sobre ArrayBuffer con un Proxy para el índice.
6. **`performance.mark/measure`** devuelven su entrada y la guardan (`getEntries*`, `clear*`).
   `PerformanceObserver.supportedEntryTypes` existe.
7. **`element.attributes` está vivo** (antes era una foto). Hay nodos Attr sueltos: `getAttributeNode`, `setAttributeNode`,
   `removeAttributeNode` y `document.createAttribute`. React 19 limpia `<html>` con `while (a.length) el.removeAttributeNode(a[0])`.
8. **`relList`** (DOMTokenList de `rel`, con `supports()`) en `link`, `a`, `area` y `form`.
9. **Los puertos que viajan solo en la lista de transferencia a un worker llegan en `event.ports`** (sin otro extremo): el worker
   de ChatGPT hace `let {ports:[p]} = e; p.addEventListener(...)`.

## Página

10. **El `load` de `<link rel=stylesheet>`.** No se disparaba nunca. El cargador de CSS por trozos de webpack/rspack
    (mini-css) espera ese `load` para seguir, y ChatGPT se quedaba en blanco esperando su hoja antes de hidratar. Ahora se
    dispara cuando la hoja ya se ha pedido. Si el enlace aún no se ha pedido, se vuelve a mirar cada 250 ms.

## Tiempo de los scripts

11. **El tiempo esperando a la red no cuenta para el límite de 12 s** (los módulos se piden de forma síncrona dentro de la tarea
    que los importa). Además, cada módulo alarga el plazo de esa tarea 6 s por MiB, como un script grande (856).
12. La comprobación del límite aguanta que el comienzo de la tarea vaya por delante del reloj (antes, al alargar el plazo, la
    resta sin signo daba «tiempo excedido» al instante).

## Trazas

13. **Las trazas dicen el archivo de cada llamada.** Los módulos se evalúan con `eval` y todos salían con el nombre del primer
    script. Ahora el texto de cada función se busca en un registro de qué texto es de qué script (`js_fuente_apunta`), y los
    módulos se evalúan con `__evalNombre(fuente, url)`.

## Pruebas

- `tests/test_web_js_188.c`: casos nuevos para la regex tras `}` y tras `of`, `?.` dentro de una llamada y de un `new`,
  `defineProperty` sobre una propiedad existente, `Object(símbolo)`, `BigInt64Array`/`BigUint64Array` y `performance`.
- `tests/test_web_worker_840.c`: el puerto que va solo en la lista de transferencia llega al worker.
- En el anfitrión, con chatgpt.com real: sin errores y con la página de entrada pintada. En QEMU (sin aceleración) los 20 MiB
  de módulos y las hojas tardan más de 9 minutos y la prueba no llegó a terminar. Lo que de verdad dice si va bien es el
  portátil.

## Pruebas que cambian

- `test_lexer_846`: nueva huella `0x385d020656fa5992`. Entre los 10036 programas aleatorios hay algunos con «/» en posición de operando que antes daban error y ahora son una regex, como en los navegadores.
- `tests/test_hilos_841.py`: acepta la comparación nueva `now < rt->task_start + 3`, que no se desborda cuando `task_start` va por delante (la red ya no cuenta para el límite de la tarea).
