# Parche 1072: observatorio: por dónde se mueve algo

<!-- SOMA_1072_OBS_MOVIMIENTO -->

Va encima del 1071. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

`src/apps/obs_act.h` (tomografía por radio con varianzas, con un solo receptor):

- De cada emisor fijo (router, tele, impresora) se aprende cuánto tiembla su intensidad en reposo; después se compara la de ahora.
  De ahí sale, por señal, la razón de verosimilitudes entre «algo se mueve en su línea» y «no».
- Para cada celda del plano se suma la evidencia de las señales cuya elipse (emisor y equipo de focos) pasa por ella. Las tranquilas
  restan: así descartan sitios.
- Salen la probabilidad de que algo se mueva y la zona que reúne el 68 %. Una señal fija sin situar que tiembla dice que algo se
  mueve, pero no dónde.

En la vista Casa: «Movimiento: vigilar», las líneas a cada señal, la franja, y «Ver las cuentas». Si el equipo cambia de sitio se
aprende el reposo otra vez.

## Pruebas

`tests/test_obs_act.c`: casas simuladas con otra ley de perturbación que la que supone el programa. Mide los avisos en falso en
reposo, cuántas veces lo nota y si el sitio de verdad cae en lo pintado, con 3, 6 y 10 emisores.
