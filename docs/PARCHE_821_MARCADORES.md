# Parche 821: marcadores del navegador

Marca: `SOMA_821_MARCADORES`. Completa el segundo punto del plan del navegador, junto con el historial (820).

## Lo que cambia

| Cómo | Qué hace |
|---|---|
| **Ctrl+D** o la **estrella** de la barra de direcciones | guarda la página en marcadores; otra vez, la quita. Lo avisa |
| **La barra de marcadores** | sale bajo la de direcciones en cuanto hay alguno, con el nombre corto de cada uno. Un clic lo abre; Ctrl+clic, en una pestaña nueva; los que no caben, en **»** |
| **Botón derecho** sobre un marcador de la barra | «Abrir en una pestaña nueva» y «Quitar de marcadores» |
| **Ctrl+Mayús+O**, o escribir «marcadores» en la barra | la página de los marcadores, con «Quitar» en cada uno |
| **Al escribir en la barra de direcciones** | primero salen hasta dos marcadores que casen (con su estrella), luego el historial |

- La estrella sale rellena y amarilla en las páginas que ya están en marcadores. En las demás aparece al pasar el puntero por la
  barra; el resto del tiempo la barra se ve como siempre.
- Caben 200 marcadores. Se guardan en `/etc/navegador_marcadores.txt`.
- Sin marcadores no hay barra de marcadores: la ventana es la de siempre.

## Cómo

- `src/apps/web_marc.c` (nuevo, puro): la lista, ponerlos, quitarlos y reordenarlos, el archivo, las sugerencias, la etiqueta
  corta de la barra y su página.
- `web_hist.c`: la cuenta de si una página casa con lo escrito pasa a ser `wh_casa`, para que la usen el historial y los
  marcadores.
- `browser.c`:
  - `marc_alterna` (Ctrl+D y la estrella) lo hace el hilo trabajador y guarda el archivo; los marcadores van con la misma llave
    que el historial.
  - `geo_of` deja sitio a la barra (`mb_y`); `mb_render` y `mb_clic` la dibujan y la atienden.
  - `pag_abre` abre la página del historial y la de marcadores (y reutiliza su pestaña).

## Pruebas

- `tests/test_web_marc_821.c` (en `make test`, 24 comprobaciones). Comprueba:
  - poner sin repetir, el título y la etiqueta corta;
  - reordenar, renombrar y las sugerencias;
  - guardar y cargar, el límite de 200 y la página.
- `tests/test_marcadores_821.py` (15 comprobaciones): lo que une la interfaz, el trabajador y el archivo.
- `navegador marcadores` en QEMU: «BIEN: 8 de 8». Comprueba Ctrl+D, el archivo, quitar, la barra, la sugerencia, el clic en la
  barra, la página y quitar desde la página. Al acabar deja los marcadores como estaban.
