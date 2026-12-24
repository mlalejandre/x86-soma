# Parche 1076: observatorio: grabar lo que se oye y comprobar el equipo

<!-- SOMA_1076_OBS_GRABADORA -->

Va encima del 1075. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

Sirve para que una sesión de pruebas en un equipo de verdad dé datos con los que ajustar los modelos sin repetirla.

- `src/apps/obs_graba.h`: el formato, una línea por cosa (una medida, un punto del recorrido, la posición calculada, el movimiento,
  el foco, el perfil de una imagen al medir con la cámara, una nota). Cada emisor es su número de orden en la sesión.
- `obs_srv.c`: `obs_srv_graba` (hasta 1,5 MB en memoria; al parar, a `/usuario/observatorio_grabacion.txt`), `obs_srv_nota`, y
  `obs_srv_comprueba`: 30 s tal cual, 20 s con el foco en el router que mejor se oye y 10 s sin él; acaba en
  `/usuario/observatorio_informe.txt`. Si no hay unidad del usuario, en la raíz.
- Opciones: «Grabar lo que se oye» y «Comprobar este equipo». Consola: `red observatorio comprueba` y `red observatorio informe`.

## Pruebas

`tests/test_obs_graba.c`: cada línea ida y vuelta, llena, estropeada, y lo que importa: una grabación reproducida por el cálculo del
movimiento da lo mismo que al grabarla. `tests/test_obs_gui.c` y `tests/prueba_observatorio.py` hacen la comprobación entera.
