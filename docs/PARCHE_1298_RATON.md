# Parche 1298: mover el ratón, pulsar y escribir rehacen solo los estilos que pueden cambiar

<!-- SOMA_1298_RATON -->

Va encima del 1297. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

## Qué pasaba

Medido en catorce webs grabadas, con el ratón paseándose por la página y escribiendo en un campo:

- **El ratón.** Al entrar en una caja con una regla como `.caja:hover .titulo` se rehacían los estilos de todo lo que tuviera dentro. En Wikipedia, 2500 elementos en muchos movimientos; en IKEA, 4000.
- **Con muchas reglas `:hover` era peor.** Cabían 1200 y, si había más (IKEA y Filmaffinity), se rehacía todo lo de dentro siempre.
- **Escribir.** Con una sola regla que mirase lo escrito (`:placeholder-shown`, `:invalid`; Bootstrap las trae), cada letra rehacía los estilos de la página entera. Marcar una casilla, también.
- **Antes de cada pasada de estilos** se volvía a leer entero el texto de cada `<style>` y a elegir la foto de cada `<img>`, aunque solo hubiera cambiado lo que hay bajo el ratón.

## Qué cambia

- Cada regla con estado (`:hover`, `:focus`, `:checked`, `:invalid`...) guarda a qué puede dar estilo: su etiqueta, su id, sus clases, sus atributos. Al cambiar el estado se marcan solo los elementos que encajan, y si la regla es de hijo directo (`>`), solo los hijos.
- La lista de reglas crece lo que haga falta.
- Escribir, marcar casillas y mover deslizadores usan lo mismo, como ya hacía el JavaScript desde el 1038.
- Las hojas y las fotos se vuelven a mirar solo si algo del documento puede haberlas cambiado.
- Un grupo de botones de opción es el de su formulario: los de otro formulario metido dentro ya no cuentan para saber si falta elegir uno.

## Medidas

Milisegundos de procesador por movimiento del ratón (el 95 % cuesta esto o menos) y por letra escrita (media):

| Web | Ratón, antes | Ratón, ahora | Escribir, antes | Escribir, ahora |
|---|---|---|---|---|
| Wikipedia | 13 | 3 | 27 | 2 |
| Marca | 2 | 1 | 90 | 4 |
| El Mundo | 6 | 6 | 50 | 1 |
| Idealo | 7 | 6 | 88 | 9 |
| El Corte Inglés | 58 | 15 | 134 | 27 |
| Correos | 61 | 7 | 83 | 5 |
| Filmaffinity | 39 | 8 | 65 | 6 |
| IKEA | 53 | 18 | 73 | 12 |
| Xataka | 23 | 3 | 43 | 1 |
| YouTube | 15 | 14 | 57 | 11 |

En YouTube, lo que queda al mover el ratón es su propio JavaScript. **Falta verlo en el T480s** (`navegador fluidez`).

## Pruebas

- `tests/web/1298/estados.html`: un árbol y una hoja al azar, con estados en todas las posiciones de los selectores. Tras cada movimiento, clic y tecla se comparan los estilos con los que salen rehaciéndolo todo. Veinticuatro semillas, sin una diferencia; quitando a propósito cada parte del marcado, la prueba falla.
- Lo mismo con las catorce webs grabadas: unos 17 millones de elementos comparados, ninguno distinto.
- `tests/web/1298/grande.html`: con 3000 elementos y 3000 reglas `:hover`, menos de 40 estilos por movimiento.
- Las 459 comprobaciones del navegador, bien.

## Archivos protegidos

`src/apps/web_page.c`, con el permiso del autor del 22 de diciembre para los parches del navegador.
