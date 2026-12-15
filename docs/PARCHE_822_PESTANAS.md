# Parche 822: pestañas como en Chrome

Marca: `SOMA_822_PESTANAS`. Tercer punto del plan del navegador.

## Lo que cambia

| Cómo | Qué hace |
|---|---|
| Hasta **20 pestañas** (eran 6) | con muchas, se estrechan: cuando no cabe el título, solo el icono, y la × en la de delante o bajo el puntero |
| **Ctrl+Mayús+T** | reabre la última cerrada, con su historial (se guardan las 10 últimas) |
| **Ctrl+Tab / Ctrl+Mayús+Tab**, **Ctrl+AvPág / Ctrl+RePág** | la siguiente / la anterior |
| **Ctrl+1 … Ctrl+8**, **Ctrl+9** | esa pestaña / la última |
| **Ctrl+clic en un enlace** | lo abre en una pestaña nueva de fondo, detrás de la actual (sin cambiar de pestaña) |
| **Botón derecho en un enlace** | «Abrir enlace en una pestaña nueva» |
| **Al volver a abrir el navegador** | vuelven las pestañas de la vez anterior; se carga la que se estaba viendo |

- Una pestaña de fondo o de la sesión anterior no gasta nada hasta que se va a ella. Las de detrás ya funcionaban así: se
  recargan al volver.
- La sesión se guarda en `/etc/navegador_sesion.txt`: una línea por pestaña, con un `*` delante la que se ve. La guarda el hilo
  trabajador como mucho cada 2 s, y solo si ha cambiado.
- Si el navegador se abre con una dirección (por ejemplo, desde otra aplicación), vuelven las pestañas de antes y esa dirección
  se abre en una nueva, al final.

## Cómo (`browser.c`)

- `MAX_TABS` 20. Los códigos de resalte (`10+i`, `30+i` y `50`) siguen sin pisarse.
- Las cerradas, en `s_cerr`; `J_REABRE` la vuelve a poner a la derecha de la actual.
- `J_FONDO` crea la pestaña sin cargarla; `tab_load` carga la dirección de una pestaña que todavía no tiene historial.
- `enlace_en` da la dirección completa del enlace bajo el puntero (con el motor aislado se pregunta al proceso, como en el menú
  del botón derecho) y la resuelve con `wn_url_resolve`.
- `ses_guarda` y `ses_restaura`. La sesión se restaura al primer `J_HOME` o `J_LOAD`.

## Pruebas

- `tests/test_pestanas_822.py` (17 comprobaciones): las teclas, el menú, las de fondo y la sesión.
- `navegador pestanas` en QEMU: «BIEN: 8 de 8». Comprueba pestaña nueva, cerrar, reabrir, el enlace bajo el puntero, la de fondo
  (detrás, sin cargar y sin cambiar de pestaña), que se carga al ir a ella, que la sesión se guarda y que se restaura (con una
  línea rota en medio).

## Lo que no hace todavía

Las pestañas de detrás se recargan al volver (pierden lo escrito en un formulario). Mantenerlas vivas pide que el motor aislado
guarde varias páginas a la vez; queda para más adelante, junto con arrastrar pestañas para reordenarlas.
