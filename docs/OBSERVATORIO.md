# El Observatorio: el mapa de las señales que rodean al equipo

<!-- SOMA_1062_OBS_NUCLEO SOMA_1063_OBS_WIFI SOMA_1064_OBS_BLUETOOTH SOMA_1065_OBS_APP -->

Una aplicación que escucha el Wi-Fi y el Bluetooth de alrededor y enseña qué aparatos hay, a qué distancia están, quién llega y
quién se va. Se abre desde Inicio («Observatorio») o con `red observatorio`; `red observatorio demo` abre una casa inventada.

## Solo escucha

- **Wi-Fi:** barridos pasivos. No se envían sondeos (probe request).
- **Bluetooth:** exploración LE pasiva. No se piden respuestas de sondeo ni se hace Inquiry, así que los clásicos que no se anuncian en
  LE no salen. `tests/prueba_observatorio.py` comprueba que mientras escucha SOMA no le manda al adaptador ninguna orden que emita.
- No se conecta a nadie ni guarda el contenido de lo que otros transmiten: solo quién emite, su intensidad y lo que anuncia en abierto.
- Lo demás del equipo sigue igual: si está conectado a una red o tiene un ratón Bluetooth vinculado, eso sí emite.
- **Dónde se guarda:** `/etc/secreto/observatorio/` (nombres, diario, escenas). Los agentes de SOMA no leen esa carpeta y no se exporta.

## Qué se puede medir y qué no

| | |
|---|---|
| Distancia | Se calcula con la intensidad. En interior, el error normal es del 50 al 100 %: por eso siempre sale su margen. Calibrar un emisor (decir a qué distancia está) lo mejora |
| Dirección | Un solo receptor no la sabe. Hasta medirla, el ángulo del radar no significa nada, y la ventana lo dice |
| Giro guiado | Se gira con el portátil en 8 pasos. El cuerpo tapa lo que queda detrás, y de comparar las 8 medidas sale la dirección aproximada. Si no está claro, no se inventa: queda con un «?» |
| Movimiento | Mira cuánto se agita la señal del propio router. Dice que algo se mueve, no qué ni dónde. Experimental |
| Móviles | Por Wi-Fi solo se oyen los routers. Por Bluetooth, los móviles cambian de dirección cada pocos minutos para que no los sigan: salen como «Anónimos» y un nombre puesto a uno se pierde. No se intenta averiguar quién es quién |

Con lo que va bien ponerle nombre es con lo de dirección fija: routers, televisores, altavoces, muchos auriculares, pulseras y balizas.

## Cómo está hecho

| Archivo | Qué hace |
|---|---|
| `src/apps/obs_nucleo.[ch]` | el cálculo, puro y en enteros: filtro de Kalman de la intensidad, distancia con margen, avisos, agenda, diario, giro, movimiento, escenas y formato de las grabaciones |
| `src/core/obs_radio.h`, `src/arch/x86_64/iwl_obs.inc` | la fuente Wi-Fi: barridos seguidos sin bloquear la conexión, las dos antenas por separado, y un anillo de balizas |
| `src/core/bt_abi.h`, `src/user/btsvc.c`, `src/core/bt.c` | la fuente Bluetooth: el proceso aislado analiza los anuncios, los promedia cada medio segundo y los deja en un anillo; el núcleo los comprueba |
| `src/apps/obs_srv.[ch]` | el servicio: un hilo que une las fuentes con el cálculo, lo guardado y la demostración |
| `src/apps/obs_radar.[ch]` | el lienzo del radar |
| `src/apps/obs_gui.[ch]` | la ventana |

**Barrer con la Wi-Fi conectada.** El barrido sale del canal del router como mucho 120 ms y vuelve otros 120 ms (como Linux con
`IWL_SCAN_TYPE_MILD`). Si la tarjeta se para, no acepta el barrido o no lo termina, el Observatorio deja de intentarlo y se queda con
las balizas del propio router. Se puede quitar en Opciones.

**Cortar.** Buscar redes, conectar o desconectar desde Ajustes corta antes el barrido en curso. Emparejar o buscar por Bluetooth
para la exploración, que sigue sola al acabar.

## Pruebas

- `tests/test_obs_nucleo.c`: el cálculo, con emisores simulados y con ruido, y archivos estropeados.
- `tests/test_obs_gui.c`: el servicio y cada vista, con radios de mentira. Con una carpeta, guarda capturas.
- `tests/test_iwl_rx_447.c`: las balizas hasta el anillo y el gestor de barridos.
- `tests/prueba_observatorio.py`: entero en QEMU, con un adaptador Bluetooth simulado.

**Sin comprobar en un equipo de verdad:** la Wi-Fi (QEMU no la tiene), la precisión de las distancias, el giro y el movimiento.

### En el T480s

1. `wifi observa 20`, sin estar conectado. Tiene que haber varios barridos, 0 fallos y dos medidas de antena en casi todas las redes.
2. Conectado a la red de casa, otra vez `wifi observa 20`. Mirar si hay fallos y si la conexión aguanta.
3. `bluetooth enciende` y `bluetooth observa 20`.
4. Abrir el Observatorio, calibrar el router a 1 o 2 m y comprobar la distancia a otras.
5. Hacer el giro guiado con el router en un sitio conocido.

## Qué falta

- Medir desde varios puntos de la casa para situar en 2D y 3D (el cálculo ya guarda desde qué punto se tomó cada medida).
- La Raspberry Pi 5: su Wi-Fi todavía no alimenta el Observatorio.
- Micrófono (eco de un tono) y cámara, como sensores de apoyo.
