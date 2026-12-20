# Parche 929: del logo de arranque al escritorio, fundido (SOMA_929_TRANSICION)

Petición: «suavizar la transición entre la splash screen y el escritorio funcional para que se note como una continuidad: una
animación en el escritorio con una primera imagen que simule exactamente la splash y que transicione a la pantalla de bienvenida,
al escritorio o a la contraseña según corresponda; solo una vez».

## Lo que se ve

Desde que acaba la BIOS se ve el logo (923). Cuando el escritorio arranca, el logo **no desaparece de golpe**: el escritorio pinta
lo que toca detrás, sin enseñarlo, y en cuanto está listo el logo se funde con ello en 0,7 s (empieza y acaba suave). Llega a:

- la **bienvenida** («Bienvenido a SOMA»), la primera vez;
- la **contraseña**, si la hay;
- el **escritorio**, si no hay ninguna de las dos.

Ocurre una vez por arranque y los dos búferes del fundido se sueltan al acabar.

## Cómo está hecho

- `fb.c`: al tomar la pantalla con el logo puesto, `fb_present` no vuelca (el logo sigue en pantalla, intacto) y el cursor no se
  pinta. `fb_arranque_tick()`, llamado en cada vuelta de los tres bucles que esperan (el del escritorio, el de la bienvenida y el
  de la contraseña), lanza el fundido cuando el logo lleva 0,7 s retenido: el de la bienvenida y el de la contraseña empiezan en
  la primera vuelta del escritorio, así que el fundido llega a lo que toca. `fb_arranque_transicion()` copia el fotograma del
  escritorio, dibuja el logo en otro búfer y, durante 0,7 s (por reloj, sin depender de lo rápida que sea la pantalla), vuelca la
  mezcla de los dos con la curva 3x² − 2x³; al final deja el fotograma del escritorio y suelta los búferes.
- El logo del fundido es exactamente el de la pantalla: `bootfb.c` dibuja con la misma función (`splash_dibuja`) para la
  pantalla y para un búfer (`bootfb_splash_a_bufer`).
- Por si acaso: si nada lanza el fundido en 4 s, se suelta sin él (nunca se queda colgado en el logo).
- Solo con el logo puesto: arranque en modo texto (`soma.texto`), la terminal, la imagen de QEMU con BIOS (sin pantalla gráfica
  del firmware) y AArch64, como antes.

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_transicion_929` (18): retiene el volcado y el cursor, los tres bucles lanzan el fundido, 0,7 s con la curva suave (que va de 0 a 256 sin pasos atrás), mezcla exacta en los extremos, suelta los búferes, el logo es el mismo dibujo, los 4 s de seguridad | ok |
| QEMU q35 + OVMF (`soma-t480s.iso`): el logo se funde con la bienvenida (capturas cada ~0,1 s) | ok |
