# Parche 1324: nombre del navegador, letra por defecto y errores como los de Chrome

<!-- SOMA_1324_NOMBRE -->

Va encima del 1323. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

El autor dejó estas tres decisiones en manos de quien hiciera el parche. Se ha elegido lo que mejor funciona en las webs de verdad.

## El nombre

SOMA decía parecerse a Safari 26. Ahora se presenta así, en un solo sitio (`src/apps/web_nombre.h`):

`Mozilla/5.0 (X11; SOMA; like Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140.0.0.0 Safari/537.36 SOMA-Browser/2.0`

Es lo que hacen Edge u Opera: a quién se parece y, detrás, quién es. Se probó en 50 webs con los dos nombres: ninguna fue a peor. **RTVE ya muestra su menú** (tomaba a SOMA por un teléfono). `navigator.userAgentData` existe y dice «SOMA-Browser».

**Una excepción, solo en la petición de red: `web.whatsapp.com`.** Su servidor no abre a ningún navegador que no esté en su lista, aunque sepa hacer lo mismo, y ahí se dice el nombre pelado de Chrome. Se abre hasta el código QR. Dentro de la página, `navigator.userAgent` sigue diciendo SOMA. Firefox lleva una lista parecida. Una web que comprueba si hay una persona delante no entra nunca en esa lista.

## La letra

Una página que no dice ninguna, o que solo pide letras que no están, sale **con remates**, como en Chrome. Las páginas de SOMA (inicio, errores) siguen sin remates. Diferencia media de puntos con Chrome en una página sin estilos: de 1,10 a 0,55.

## Los errores

- **En una página web, los mensajes de JavaScript van en inglés y con las palabras de Chrome**: `Cannot read properties of undefined (reading 'x')`, `a.b.c is not a function`. Hay webs que los miran. La tabla está en `web_js_ingles.inc`. **Lo de SOMA sigue en castellano**: `js`, los programas y los avisos del sistema.
- **Un selector que no se entiende es un error** (`querySelector`, `querySelectorAll`, `matches`, `closest`). Antes no daba resultados. jQuery cuenta con ese error para buscar a su manera `div:visible` o `li:eq(0)`.
- **`createElement('<div>')`** y otros nombres que no valen dan `InvalidCharacterError`.
- **Los errores del documento son `DOMException`** con su nombre y su número (`NotFoundError`, `HierarchyRequestError`). Salían como un `Error` cualquiera con el nombre dentro del texto.
- **Error al leer un programa**: el mensaje va limpio y el sitio, en la pila. La consola sigue diciendo la columna y el trozo.
- Los selectores con pseudoelemento (`::before`) no encuentran nada, y `[a=1]`, `#1a` o `:nth-child(2n+)` no valen, tampoco en una hoja de estilos.

## Pruebas

`tests/web/1324/`: 199 casos con lo que da Chrome (mensajes, selectores, letra). Las webs grabadas dan los mismos errores que antes, ahora en inglés, y uno menos en elmundo.es. test262 rápido y ASan, sin novedad. Una vuelta de `matches` y `closest` con un selector largo cuesta un 15 % más.

## Sin hacer

De 112 mensajes comparados, 69 son iguales a los de Chrome letra por letra. En los demás el tipo de error es el mismo casi siempre y cambian las palabras. No se dan todavía algunos errores al leer un programa (`let a; let a`, `return` suelto, `await` fuera de una función).

Nada se ha medido en el T480s.

## Archivos protegidos

`src/user/websvc.c` (dos memorias grandes pasan al montón, para que el programa del navegador quepa en sus 12 MB), `src/apps/web_net.c` (usa el nombre de `web_nombre.h`) y `src/apps/web_page.c` (el nombre y la letra por defecto). El autor dio permiso el 30 de diciembre de 2026 para tocar lo que hiciera falta en la tanda del navegador.
