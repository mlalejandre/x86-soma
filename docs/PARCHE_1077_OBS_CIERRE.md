# Parche 1077: Observatorio: el cierre de la serie

<!-- SOMA_1077_OBS_CIERRE -->

Va encima del 1076. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

Los parches 1062 a 1076 se escribieron sobre un `main` en el que la imagen del núcleo de aarch64 no tenía sitio: en esa
arquitectura el Observatorio iba recortado (sin plano de la casa, movimiento, medida con cámara, foco ni grabadora, y compilado
buscando tamaño). Desde que el límite de esa imagen se subió, ya no hace falta. Este parche lo quita:

- El Observatorio se compila igual en x86_64 y en aarch64: desaparece la condición `OBS_CASA` de `obs_srv.c`, `obs_gui.c` y
  `tests/test_obs_gui.c`, y del `Makefile` las opciones de compilación propias de aarch64 para estos ficheros.
- Las órdenes `red observatorio carga`, `comprueba` e `informe` están en las dos arquitecturas.
- En aarch64 sigue sin haber radio para el Observatorio (la Wi-Fi Intel y el Bluetooth por USB son de x86_64): allí corre la
  demostración. Lo único condicionado a x86_64 es hablar con esas dos fuentes.
- `CLAUDE.md` gana las notas para quien toque el Observatorio en otra sesión.

No cambia nada de lo que hace el programa en x86_64.

## Pruebas

Las de toda la serie, sobre el árbol final: `test_obs_nucleo`, `test_obs_meta`, `test_obs_pos`, `test_obs_hab`, `test_obs_act`,
`test_obs_mira`, `test_obs_graba`, `test_obs_gui`, `test_iwl_rx_447` y `tests/prueba_observatorio.py` (QEMU). Las dos arquitecturas
compilan con `WERROR=1`; en aarch64 quedan más de 15 MB hasta el límite de la imagen.

Sin probar en un equipo de verdad: todo lo que depende de la radio y de la cámara. Los pasos para hacerlo están al final de
`docs/OBSERVATORIO.md`; lo primero, «Comprobar este equipo».
