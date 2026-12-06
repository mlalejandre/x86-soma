# Parche 527 — Cerrar el navegador devuelve su memoria

<!-- SOMA_527_MEMORIA -->

## El fallo

Al cerrar la ventana del navegador, la RAM no bajaba. Medido en QEMU con `ram base` / `ram -v`, abriendo `pesado2.html`:
arranque 64 MiB, con la página abierta 134 MiB, y tras cerrar el navegador 143 MiB.

Al cerrar la ventana se quedaba todo vivo:

- el proceso aislado del motor web, con su montón y su superficie (`web_r3.c`);
- la copia del fotograma que guarda el núcleo;
- las pestañas y su historial.

Nadie llamaba a `web_r3_stop`.

## El arreglo

- `src/ui/gui_minimizar.c`: al cerrar la ventana del navegador, tanto la que está a la vista como la apartada, se llama a
  `browser_close()`.
- `src/apps/browser.c`: `browser_close()` encola el trabajo `J_SHUT`. El hilo del navegador lo hace cuando no está a mitad de
  otro trabajo:
  - quita las pestañas y el historial;
  - para el motor (`web_r3_liberar`), o deja la página en blanco si es el motor del núcleo;
  - al volver a abrir el navegador, sale la página de inicio con un proceso nuevo.
- `src/arch/x86_64/web_r3.c`: `web_r3_liberar()` hace tres cosas:
  - para el proceso, lo que devuelve al sistema sus marcos;
  - suelta la copia del fotograma y la imagen pedida;
  - borra el estado publicado, para que el navegador no tome la parada por una caída y lance otro proceso por su cuenta.

  Las cookies y el almacenamiento guardados se conservan.

## Medidas (QEMU, 1,5 GiB, `pesado2.html`)

| | antes | después |
|---|---|---|
| RAM tras cerrar el navegador (arranque: 64 MiB; con la página: 134 MiB) | 143 MiB (+82 MiB) | 105 MiB (+41 MiB) |
| Abrir y cerrar 3 veces (`pesado2`, `chart2`, `pesado2`) | — | 104, 104, 113 MiB: no crece en cada vuelta |
| Volver a abrirlo tras cerrarlo | — | carga bien (`chart2.html`: los mismos píxeles que antes) |

Lo que queda tras cerrarlo (+41 MiB) es casi todo **montón del núcleo**: `kmalloc` reserva páginas y `kfree` nunca las devuelve
(`src/core/mem.c`). El montón libre que deja el navegador (unos 25-32 MiB) se reutiliza, pero sigue contando como memoria en uso.
Devolver esas páginas toca `mem.c`, que es un archivo protegido: va en un parche aparte si hay permiso.

## Pruebas

| Prueba | Resultado |
|---|---|
| Abrir y cerrar el navegador tres veces en QEMU y medir con `ram -s` / `ram -v` | ver «Medidas» |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, html, jsrun): 52 bien, ninguna falla |
