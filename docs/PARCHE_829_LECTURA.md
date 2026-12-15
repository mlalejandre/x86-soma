# Parche 829: el modo lectura del navegador

Marca: `SOMA_829_LECTURA`. Otra de las piezas que quedaban fuera de los cinco puntos del plan (consola, modo lectura).

## Lo que cambia

- **Ctrl+Mayús+L**, o «Modo lectura» en el menú del botón derecho, enseña **solo el artículo** de la página en una página limpia:
  - letra grande con serifa y 680 px de ancho;
  - colores suaves, que siguen el tema del escritorio;
  - arriba, el título y el enlace a la página original.
- Se quitan los menús, las cabeceras, los pies, los laterales, los formularios y los botones (`nav`, `header`, `footer`, `aside`,
  `form`, `button` y sus roles ARIA). Si la página tiene `<article>` o `<main>`, se queda solo con lo de dentro.
- Los bloques de texto son párrafos (las negritas y cursivas quedan en el texto). Las líneas cortas y sin punto al principio de
  un bloque son títulos. El título de la página no se repite.
- **Ctrl+Mayús+L otra vez**, o Atrás, vuelve a la página.

Arreglado de paso: Ctrl+L (ir a la barra de direcciones) ya no se queda con Ctrl+Mayús+L.

## Cómo

- `web_layout.c`: `wl_texto_vis` (828) tiene un modo lectura (`sw_fuera_lectura`).
- Canal: `W3C_TEXTO` lleva `a[0]` = modo lectura.
- `browser.c`: `lec_hace` (hilo trabajador) escribe `/sys/lectura_web.html` y va a ella; `lec_alterna` entra o vuelve.

## Pruebas

- `tests/test_lectura_829.py` (9 comprobaciones).
- `navegador lectura` en QEMU: «BIEN: 5 de 5». Comprueba que entra, los títulos, el párrafo con negrita y cursiva entero, que no
  salen ni el menú ni el título repetido, y que vuelve.

## Lo que no hace todavía

Las imágenes del artículo: el modo lectura es solo texto.
