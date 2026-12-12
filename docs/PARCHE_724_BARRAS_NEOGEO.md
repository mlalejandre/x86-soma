# Parche 724 — Barras de desplazamiento y Neo Geo AES / MVS

Marcador: `SOMA_724_BARRAS_NEOGEO`

## Barras de desplazamiento

Hasta ahora las barras de Consolas solo se pintaban. Con 13 000 juegos en «Todos los juegos», la rueda no basta para llegar a la
mitad del catálogo. Ahora:

- **El tirador se arrastra**, y la rejilla lo sigue sin deslizarse. Aunque el ratón salga de la pista, la barra queda en el
  principio o el final.
- **Pulsar en la pista**, fuera del tirador, avanza o retrocede una página (media fila menos que el alto visible). La rejilla llega
  deslizándose, como con la rueda.
- **Con el ratón encima** la barra se ensancha y se aclara; mientras se arrastra, más todavía.
- **Dónde hay barra:**
  - la rejilla de la Juegoteca;
  - la lista de consolas de la barra lateral;
  - y ahora también la ficha de cada consola, que en una ventana baja no cabía y se cortaba. Ahora se desplaza con la rueda y con
    su barra.
- La ficha de un juego no la necesita: ajusta la reseña al alto disponible.

Cómo está hecho (`md_juegoteca.inc`):
- `barra_v()` pinta la barra, guarda dónde quedó y deja una zona `H_BARRA` para el ratón, algo más ancha que la barra.
- `barra_pulsa()` se llama al pulsar: agarra el tirador o pasa una página.
- `barra_arrastra()` se llama desde `md_app_mouse` mientras el botón sigue pulsado.

## Neo Geo: AES o MVS

Los dos modos ya existían en el emulador, pero se elegían sin preguntar, según la BIOS que se encontrara. Diferencias:

| | AES (consola) | MVS (recreativa) |
|---|---|---|
| Partidas | Tarjeta de memoria | Memoria de la placa |
| Select | Select | Moneda |
| Bit 7 de REG_STATUS_B | 0 | 1 |

### La elección

- **Con la Neo Geo**, el botón de región de la barra (icono de chip) dice **Auto**, **AES** o **MVS** y pasa de uno a otro.
  También se cambia con `megadrive neogeo auto|aes|mvs`. Se guarda en `/etc/consolas.conf` (`NEOGEO n`, junto a `IMAGEN n`) y
  cuenta al abrir el juego.
- **Qué BIOS se busca** (`busca_bios` en `md_app.c`):
  - **Auto**: como antes, la primera que haya. La Universe BIOS, que va primero, hace de AES.
  - **AES**: una de consola.
  - **MVS**: una de recreativa (las que llevan `*` en `NG_PIEZAS`). Si no hay ninguna, la Universe BIOS en modo MVS; la
    Universe BIOS lee el modo del registro de la placa.
  - Si no hay ninguna del tipo pedido, la que haya, y el modo sigue a esa BIOS: una BIOS de MVS no funciona en una placa de AES.
- **`neogeo.zip`** de MAME trae las dos BIOS. La región lleva `EMU_NG_AES` o `EMU_NG_MVS` y `ng_bios_zip` elige la que se pide.

### El reloj del MVS (uPD4990)

La placa MVS tiene un reloj calendario que la BIOS lee al arrancar y en los menús. Antes solo daba la señal de un segundo y no
se podía leer. Ahora se programa por su puerto serie y lleva la hora de SOMA:

- **Entrada** por `REG_RTCCTRL` (`$380051`): bit 0 DATA, bit 1 CLK, bit 2 STB.
- **Salida** por `REG_STATUS_A` (`$320001`): bit 7 DATA OUT; bit 6 TP, la señal de tiempo.
- **Registro**: 52 bits (48 de fecha en BCD y 4 de orden). Entra un bit con cada subida de CLK, el de abajo primero. La orden
  se ejecuta al subir STB:

  | Orden | Qué hace |
  |---|---|
  | 0 | Retener |
  | 1 | Desplazar |
  | 2 | Poner la hora |
  | 3 | Leerla |
  | 4 a 7 | TP a 64, 256, 2048 o 4096 Hz |
  | 8 a 11 | TP cada 1, 10, 30 o 60 s |

- **La hora**:
  - avanza con los cuadros de la consola (59,19 por segundo), con meses, años bisiestos y día de la semana;
  - al cargar el juego se pone en la hora local de SOMA. El proceso de la consola (ring 3) no tiene reloj, así que se la pasa el
    núcleo con la orden de arrancar (`a[4]` y `a[5]`, en `emu_hora_s`).
- **Partidas guardadas**: el reloj no va en ellas (está detrás de `p` en `struct ng`), así que las de antes siguen valiendo y
  cargar una no atrasa la hora.

## Pruebas

- **`test_mdapp_372`** (+37):
  - **Rejilla**: arrastrar el tirador a media pista lleva a la mitad del catálogo; más allá del final o del principio se queda en
    el borde; al soltar se suelta y mover el ratón sin botón no desplaza. Pulsar debajo o encima del tirador pasa una página y la
    rejilla llega deslizándose.
  - **Lista de consolas**: su barra se arrastra y se pulsa.
  - **Ficha de consola**: en 420 px tiene barra, rueda y página, y en la ventana grande cabe entera.
  - **AES/MVS**:
    - qué BIOS se busca en cada modo, también sin BIOS del tipo pedido;
    - se guarda y se recuerda al abrir;
    - el botón con la Neo Geo;
    - `megadrive neogeo`.
- **`test_ng_692`** (+9): el reloj por sus registros, como lo usa la BIOS:
  - leer la hora; un segundo después;
  - ponerla, con el paso de 1999 a 2000;
  - el 29 de febrero;
  - TP a 1 Hz y a 4096 Hz;
  - el bit de MVS.
- **`test_ngzip_694`** (+4): `neogeo.zip` con las dos BIOS: MVS, AES y Auto, y el reloj en hora.
- **QEMU** (`prueba_consolas_577`): neogeo, neozip, ngcd, md y mdpy, 44/44.
