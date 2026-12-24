# Parche 1073: observatorio: medir una habitación con la cámara

<!-- SOMA_1073_OBS_MEDIR -->

Va encima del 1072. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

`src/apps/obs_mira.h`:

- **La cámara como brújula**: de cada imagen, el perfil de cómo cambia la luz de una columna a otra. Lo que ahora está en el centro
  estaba `s` columnas a un lado en la imagen de referencia: se ha girado `atan(s/f)`.
- **La vuelta se cierra** en la primera esquina: son 360 grados. De ahí sale la focal `f` sin saber qué cámara es. Si no puede ser
  la de ninguna cámara, o las dos vueltas no concuerdan, la medida no vale.
- **Cada esquina**, vista con rumbos `a` y `c` desde dos sitios separados `b`: a `b sen(c) / sen(c - a)` del primero, con su margen.
- Con cuatro esquinas se ajusta un rectángulo; lo que se apartan de él es una comprobación aparte.
- Se corrige que la cámara no está sobre el eje de giro.

El asistente está en `obs_casa.inc`; la habitación medida va al plano, donde se mueve y se gira.

## Pruebas

`tests/test_obs_mira.c`: salas dibujadas (paredes con dibujo y trozos lisos, ruido, exposición que cambia, pulso al apuntar, pasos
que no miden lo que se cree). `tests/test_obs_gui.c` hace el asistente entero con una cámara de mentira.

No se ha probado con una cámara de verdad.
