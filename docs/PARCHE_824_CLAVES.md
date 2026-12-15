# Parche 824: el navegador guarda y rellena las contraseñas

Marca: `SOMA_824_CLAVES`. Segunda parte del cuarto punto del plan del navegador (formularios).

## Lo que cambia

- Al entrar en un sitio, la página envía un formulario con una contraseña. Si no estaba guardada, arriba a la derecha sale
  **«¿Guardar la contraseña?»** con el usuario y el sitio, y tres botones: **Guardar**, **Nunca** (en este sitio) y **Ahora no**
  (o Esc). Si estaba guardada con otra contraseña, sale **«¿Actualizar la contraseña?»**; si es la misma, no sale nada.
- La próxima vez que se abra una página de ese sitio, el navegador **rellena** el usuario y la contraseña del formulario de
  entrada. Solo rellena campos vacíos: nunca pisa lo que se haya escrito.
- **La página de contraseñas** se abre escribiendo «contraseñas» (o «claves») en la barra. Tiene los sitios guardados con su
  usuario, sin enseñar nunca la contraseña, y los sitios marcados como «nunca». Cada uno se puede quitar.

## Seguridad

- Se guardan en `/etc/secreto/navegador_claves.txt`:
  - Con contraseña de sesión, el llavero de SOMA (395) lo guarda **cifrado** (AES-128-GCM).
  - Sin ella, el archivo queda sin cifrar; la página de contraseñas lo avisa.
  - En los dos casos, los agentes de SOMA no pueden leerlo nunca.
- Con el llavero todavía cerrado (antes de desbloquear la sesión), el archivo no se puede leer, así que tampoco se escribe: se
  perdería lo que hay. Lo avisa y vuelve a probar más tarde.
- Solo se ofrece guardar en páginas de la red (`http` y `https`).
- La copia de la contraseña de la burbuja se borra al responder, y los búferes del archivo, al usarlos.

## Cómo

- `src/apps/web_claves.c` (nuevo, puro):
  - las cuentas, «nunca» y qué ofrecer (nada, guardar o actualizar);
  - el archivo;
  - la página sin contraseñas.
- `web_page.c`:
  - `claves_captura` al enviar el formulario (también `form.submit()` desde JavaScript). El usuario es el campo de texto, correo
    o teléfono que va antes de la contraseña, o el que tiene `autocomplete=username`.
  - `wp_autollena` rellena el formulario.
- Canal: `W3C_AUTOLLENA` y la contraseña enviada en el estado (`cl_seq`...).
- `browser.c`: la burbuja (`cl_render`, `cl_click`, `cl_responde`). El hilo trabajador carga, escribe y rellena.

## Pruebas

- `tests/test_web_claves_824.c` (en `make test`, 19 comprobaciones). Comprueba:
  - qué ofrecer, guardar, actualizar sin repetir y «nunca»;
  - el archivo y las líneas rotas;
  - que la página no enseña contraseñas;
  - que al quitar una cuenta no quedan restos en la memoria, y el límite de 100.
- `tests/test_claves_824.py` (12 comprobaciones): lo que une las piezas y las reglas de seguridad.
- `tests/prueba_claves_824.py`: de punta a punta con un sitio de la red en el anfitrión. Da «BIEN: 6 de 6»: ofrecer, guardar, el
  archivo, rellenar al volver, no repetir y la página sin la contraseña.

## Lo que no hace todavía

Elegir entre varias cuentas del mismo sitio (rellena la primera) y detectar entradas hechas solo con JavaScript, sin formulario.
