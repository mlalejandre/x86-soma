# Parche 825: el botón de descargas del navegador

Marca: `SOMA_825_DESCARGAS`. Tercera parte del cuarto punto del plan del navegador.

## Lo que cambia

Desde el 733 el navegador descarga los archivos con el Gestor de descargas, y la descarga se ve en la pestaña. Faltaba lo que
tienen Chrome y Safari a mano:

- **Un botón de descargas** a la derecha de la barra de direcciones. Sale en cuanto se empieza una descarga desde que se abrió el
  navegador; antes, la ventana es la de siempre. Un aro de puntos dice cuánto llevan las que están bajando.
- **Al empezar una**, su panel se abre solo unos segundos. No se cierra mientras el puntero está encima.
- **El panel** tiene las cinco últimas descargas, cada una con su nombre y cómo va: «23 % · 143 KB de 600 KB», «Hecha ·
  600 KB», «En pausa» o el error.
  - Un clic en una acabada la abre con su aplicación.
  - Las que bajan tienen **Pausa**; las paradas, **Seguir** o **Reintentar**.
  - Abajo, **Abrir la carpeta** (en Archivos) y **Ver todas** (el Gestor de descargas).

## Cómo (`browser.c`)

- `dl_mira` copia las últimas descargas de esta vez (`gd_info_i`), solo cuando cambia `gd_version`, al pintar.
- `geo_of` deja sitio al botón (`dl_x`); `dl_boton`, `dl_panel` y `dl_clic` lo dibujan y lo atienden.
- Pausa, Seguir y Reintentar llaman al Gestor (`gd_pausa`, `gd_reanuda`).

## Pruebas

- `tests/test_descargas_825.py` (9 comprobaciones).
- `tests/prueba_descargas_825.py`: de punta a punta. El anfitrión sirve un `.zip` de 600 KB (con rangos, como un servidor de
  verdad). Da «BIEN: 5 de 5»:
  - sin botón al principio;
  - botón y panel al empezar;
  - la descarga acaba con su tamaño;
  - el panel dice «Hecha»;
  - el panel se cierra solo.
