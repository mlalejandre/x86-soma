# Parche 529 — El montón del núcleo devuelve la memoria que ya no usa

<!-- SOMA_529_MONTON -->

Continúa el 527. Toca `src/core/mem.c`, que está en `protected.txt`; tengo tu permiso expreso.

## El fallo

`kmalloc` pide páginas al PMM cuando le falta sitio, pero `kfree` no las devolvía nunca. Lo que reservaba una aplicación seguía
contando como memoria en uso hasta apagar, aunque ya estuviera libre. Le pasaba al navegador, a la conversión de la Wikipedia y a
cualquier documento grande. Tras el 527, al cerrar el navegador aún quedaban +41 MiB, casi todo montón libre.

## El arreglo (`src/core/mem.c`)

Cuando un `kfree` deja libre el último bloque del montón (el que acaba en el tope) y ese bloque pasa de 4 MiB:

- se le dejan 1 MiB, para no pedir y devolver páginas a cada momento;
- las páginas de detrás se desmapean y vuelven al PMM;
- el tope, los bytes mapeados y la lista de libres quedan al día. `kheap_check` lo sigue comprobando todo.

Si después hace falta más, el montón vuelve a crecer como siempre. Solo se tocan páginas libres, y los núcleos secundarios
vacían su TLB antes de cada trabajo (`smp.c`), así que ninguno puede tener la dirección vieja de una página devuelta.

`ram -v` muestra cuánto se ha devuelto: «Devuelto al sistema».

## Medidas (QEMU, 1,5 GiB, `pesado2.html`; arranque: 64 MiB)

| | 526 | 527 | 529 |
|---|---|---|---|
| Con la página abierta | 134 MiB | 134 MiB | 103 MiB |
| Tras cerrar el navegador | 143 MiB | 105 MiB | 87 MiB |
| Abrir y cerrar 3 veces (`pesado2`, `chart2`, `pesado2`) | — | 104, 104, 113 MiB | 87, 87, 87 MiB |

Lo que queda tras cerrarlo (+23 MiB) son cachés del núcleo que siguen vivas (fuentes, iconos, el hilo del navegador) y bloques que
no están al final del montón. `heap` sigue diciendo «Integridad: OK».

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_heap` (anfitrión, ASan): un bloque de 5 MiB que se libera devuelve sus páginas, el montón vuelve a crecer, un bloque vivo detrás impide recortar, y `kheap_check` da 0 | 113 comprobaciones, 0 fallos |
| QEMU: abrir y cerrar el navegador tres veces, `ram -s` y `heap` | ver «Medidas»; integridad OK |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, html, jsrun): 53 bien, ninguna falla; `test_heap`: 113 comprobaciones, 0 fallos; en QEMU, `escritorio prueba todas`: las 35 aplicaciones se abren, se apartan, se traen y se cierran, integridad del montón correcta |
