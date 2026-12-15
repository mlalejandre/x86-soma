# Parche 820: historial del navegador y barra de direcciones que sugiere

Marca: `SOMA_820_HISTORIAL`. Segundo punto del plan del navegador (tras 818 y 819).

## Lo que cambia

- **El historial**. Cada página que termina de cargar se apunta, venga de la pestaña que venga. Se guarda con su título, la hora
  y las veces que se ha visitado. Queda en `/etc/navegador_historial.txt`: sigue ahí después de reiniciar. Caben 300 páginas;
  al llegar la 301 sale la más antigua.
- **La página del historial**. Se abre con **Ctrl+H**, o escribiendo «historial» en la barra.
  - Las páginas van por días (Hoy, Ayer, «12 de diciembre de 2026»), con la hora y el sitio de cada una.
  - El enlace «Borrar el historial» lo vacía.
  - Sigue el tema claro u oscuro del escritorio.
  - Si ya hay una pestaña con el historial, se usa esa, al día.
- **La barra de direcciones sugiere**, como la de Chrome.
  - Al escribir, debajo sale una lista. Primero lo escrito: «Ir a» si parece una dirección, o «Buscar en DuckDuckGo». Después,
    hasta cinco páginas del historial: todas las palabras escritas tienen que estar en su dirección o en su título. Van primero
    las que empiezan por lo escrito, luego las más visitadas y las más recientes.
  - **↓ / ↑** eligen, **Intro** va y **Esc** cierra la lista. También con el ratón.
  - Si lo escrito es el principio de un sitio visitado, se **completa en la misma barra**, seleccionado («es.wi» →
    «es.wikipedia.org/»). Escribir sigue, borrar quita lo completado e Intro va a la dirección completa.

## Cómo

- `src/apps/web_hist.c` (nuevo, puro): la lista, el formato del archivo (una línea por página: hora, veces, dirección y título,
  separados por tabuladores), las sugerencias, lo que se completa y la página del historial.
- `browser.c`:
  - El hilo trabajador apunta cada página al quedar cargada (`hist_apunta`) y guarda el archivo como mucho cada 3 s. Nunca lo
    hace el hilo del escritorio, que no espera al disco.
  - La lista la tocan el trabajador y la interfaz: va con una llave.
  - En la barra: `url_key` (lista, flechas, completar), `sug_render` (la lista, encima de la página) y `hist_abre` (Ctrl+H).
- No se apuntan las páginas de SOMA (`file:///sys/`), ni `about:`, `data:` o `javascript:`, ni las direcciones de más de 600 caracteres.

## Pruebas

- `tests/test_web_hist_820.c` (en `make test`, 32 comprobaciones). Comprueba:
  - qué se apunta, repetir una página y el título que llega tarde;
  - las sugerencias (palabras, sin `www.`, las más visitadas primero) y lo que se completa;
  - guardar y cargar, las líneas rotas y el límite de 300;
  - la página: Hoy, Ayer y la fecha con la hora de Madrid, títulos escapados y una página que no cabe.
- `tests/test_historial_820.py` (21 comprobaciones): lo que une la barra, el trabajador y el archivo.
- `navegador historial` en QEMU, con el motor aislado: «BIEN: 8 de 8». Visita dos páginas y comprueba el historial y su
  archivo. En la barra comprueba las sugerencias, flecha abajo e Intro, completar y borrar lo completado. Después abre la página
  del historial y la borra con su enlace. Al acabar deja el historial como estaba.

## Lo siguiente

Los marcadores (Ctrl+D, la estrella de la barra, la barra de marcadores y su página), que también saldrán en las sugerencias.
