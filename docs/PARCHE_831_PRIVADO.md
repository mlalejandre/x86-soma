# Parche 831: modo privado del navegador

Marca: `SOMA_831_PRIVADO`.

## Lo que cambia

El navegador tiene un modo privado, como la ventana de incógnito de Chrome o la navegación privada de Safari.

**Cómo entrar:**

- Ctrl+Mayús+N;
- en el menú del botón derecho, «Nueva ventana privada»;
- sobre un enlace, «Abrir enlace en modo privado».

**Al entrar**, las pestañas normales se apartan, y su sesión queda guardada. Se empieza con una sola pestaña, que explica el modo.
La barra se vuelve morado oscuro y arriba a la derecha sale la pastilla «Privado».

**Mientras dura:**

- no se apunta nada en el historial ni en la sesión;
- no se ofrece guardar contraseñas; las guardadas sí se rellenan;
- las páginas no ven las cookies ni el `localStorage` de la navegación normal. Empiezan sin nada, y lo que guarden se tira al salir;
- la caché de subrecursos se vacía al entrar y al salir.

**Para salir:**

- la pastilla (al pasar el ratón dice «Salir»);
- Ctrl+Mayús+N otra vez;
- «Salir del modo privado» en el menú;
- o cerrar la ventana.

**Al salir:**

- se cierran las pestañas privadas;
- las pestañas cerradas en privado ya no se pueden reabrir con Ctrl+Mayús+T;
- vuelven las pestañas normales como estaban, con sus cookies y su almacenamiento.

Las descargas y los marcadores se quedan, porque los pidió el usuario. La página del modo lo explica, como Chrome: tampoco oculta la
actividad a las webs ni a quien gestiona la red.

## Cómo

- **Motor.** `wp_privado` (`web_page.c`):
  - al entrar, exporta las cookies (`wn_cookie_export`) y el almacenamiento (`wp_store_export`) a memoria, y los vacía;
  - al salir, vacía lo privado e importa lo apartado.
- **Canal.** En x86_64 llega al proceso de ring 3 con la orden `W3C_PRIVADO`, al final de la lista. Mientras dura el modo,
  `websvc` no entrega copias de cookies ni de almacenamiento al núcleo (`save_state`). Así lo privado no sale del proceso.
- **Si el proceso del motor se reinicia en privado**, el nuevo recupera la copia normal del núcleo y el navegador le manda otra
  vez `W3C_PRIVADO`. Lo normal vuelve a quedar apartado.
- **Navegador.** En `browser.c`:
  - `priv_entra` / `priv_sale` guardan y devuelven la lista de pestañas;
  - `hist_apunta`, `ses_guarda` y `cl_mira` no hacen nada en privado.

## Pruebas

- `tests/test_privado_831.py` (en `make test`, 15 comprobaciones).
- `navegador privado` en QEMU: «BIEN: 6 de 6». Comprueba:
  - que entra;
  - que una página privada no ve el `localStorage` normal;
  - que no hay nada en el historial ni en la sesión;
  - que al salir vuelven las pestañas;
  - que vuelve el dato normal, no el privado.
