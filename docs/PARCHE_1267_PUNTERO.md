# Parche 1267: El puntero y el reloj, en su sitio

<!-- SOMA_1267_PUNTERO -->

Va encima del 1266. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Salió instalando ReactOS desde su CD.

## El puntero

En un sistema con ventanas, el puntero del PC podía empezar lejos del de SOMA y no casar hasta tocar un borde de la pantalla. A veces era peor: se volvía loco y pulsaba botones solo.

- **Un ratón recién encendido no manda nada hasta que se mueve.** El de SOMA mandaba en ese instante lo que faltaba para casar los dos punteros. Pillaba al sistema a medio prepararse y desde ahí leía los datos descuadrados.
- **Con una pantalla nueva, SOMA ya no da por hecho que el puntero está en el centro.** Al primer movimiento lo lleva a la esquina, donde seguro que para, y de ahí a su sitio. Es un cuarto de segundo, una vez por pantalla.

Solo pasa en pantallas de ventanas (VESA y las de 640 puntos). Los juegos en 320 × 200 no cambian.

## El reloj

Al reiniciar el PC desde dentro, su reloj volvía a la hora a la que se había encendido. Tras una instalación larga iba atrasado, y las fechas de los archivos también. Ahora sigue donde iba.

## Cómo está hecho

- `pcp_mueve` y `pcp_saca` (`src/apps/pc_raton.c`): `quieto` y `casa`.
- `pcm_reinicia` (`src/apps/pc_maq.c`).

## Comprobado

- `test_pc_puntero_1267`, y las de siempre del ratón (`test_pc_ide_1220`).
- ReactOS 0.4.14: el puntero sale centrado y cae donde se señala; el reloj, en hora tras dos reinicios.
- **Sin comprobar**: Windows 95 y 3.1.

## Archivos protegidos

No toca ninguno.
