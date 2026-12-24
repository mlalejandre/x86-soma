# El Observatorio: el mapa de las señales que rodean al equipo

<!-- SOMA_1062_OBS_NUCLEO SOMA_1063_OBS_WIFI SOMA_1064_OBS_BLUETOOTH SOMA_1065_OBS_APP SOMA_1066_OBS_NOMBRES SOMA_1066_OBS_RECORRIDO SOMA_1067_OBS_PREGUNTA SOMA_1067_OBS_LUGARES -->

Una aplicación que escucha el Wi-Fi y el Bluetooth de alrededor y enseña qué aparatos hay, a qué distancia están, quién llega y
quién se va. Se abre desde Inicio («Observatorio») o con `red observatorio`; `red observatorio demo` abre una casa inventada.

## Solo escucha

- **Wi-Fi:** barridos pasivos. No se envían sondeos (probe request).
- **Bluetooth:** exploración LE pasiva. No se piden respuestas de sondeo ni se hace Inquiry, así que los clásicos que no se anuncian en
  LE no salen. `tests/prueba_observatorio.py` comprueba que mientras escucha SOMA no le manda al adaptador ninguna orden que emita.
- No se conecta a nadie ni guarda el contenido de lo que otros transmiten: solo quién emite, su intensidad y lo que anuncia en abierto.
- Lo demás del equipo sigue igual: si está conectado a una red o tiene un ratón Bluetooth vinculado, eso sí emite.
- **Dónde se guarda:** `/etc/secreto/observatorio/` (nombres, diario, escenas). Los agentes de SOMA no leen esa carpeta y no se exporta.

## Reconocer por el nombre

Muchos Bluetooth cambian de dirección cada pocos minutos, pero algunos dicen su nombre («iPhone de Marcos», unos auriculares, una
pulsera). A esos se les reconoce por el nombre: son un solo emisor aunque cambien de dirección, con su historial, su nombre puesto
y sus apuntes en el diario. Dos aparatos con el mismo nombre se verán como uno.

- Solo se usa lo que el aparato dice de sí mismo. A los que no dicen nada no se les sigue: no se usan las técnicas que deshacen el
  cambio de dirección a partir de otros datos del anuncio.
- Muchos aparatos solo dan el nombre en la respuesta de sondeo, que hay que pedir. **Opciones > Preguntar su nombre a los Bluetooth**
  lo hace (exploración activa). Viene apagado: con él puesto, el equipo emite una pregunta a cada aparato y deja de ser solo oyente.

## Preguntarle a un emisor

En la ficha de un Bluetooth que admite conexiones, **Preguntarle quién es** conecta un momento con él, lee lo que cualquier
aparato le dice a quien se lo pide (su nombre, su fabricante y su modelo) y desconecta. No empareja, no escribe nada y no toca lo
que pida cifrado. Es una acción de la persona, emisor por emisor; nunca se hace sola. Está pensada para los aparatos propios:
conectarse a los de otros, aunque sea para leer esto, ya no es escuchar. En la consola: `bluetooth pregunta AA:BB:CC:DD:EE:FF [aleatoria]`.

## Lugares

Un lugar («Salón») es la escena de antes, que ahora aprende:

- **Lo normal de cada emisor:** su nivel medio y cuánto suele variar. Una tele que baila 9 dB no es una variación; un router que nunca
  se mueve y hoy llega 9 dB más flojo, sí (más de 3 veces su vaivén, y al menos 6 dB).
- **Los ocasionales:** el que estaba en menos de la mitad de las visitas no se echa en falta.
- **El plano:** si se guardó después de un recorrido, lleva el sitio de cada emisor. Al volver al lugar el plano se pone solo en el
  radar. Vale con el equipo donde estaba y mirando al mismo lado; al salir del lugar se quita.
- **Dónde estoy:** si lo que se oye se parece un 70 % o más a un lugar, el panel lo dice, con los cambios que haya.

Se aprende una vez por minuto mientras el parecido pasa del 80 %, así que un cambio que dura acaba siendo lo normal.

## Lo que cada emisor dice de sí mismo

Además del nombre y la intensidad, las balizas Wi-Fi y los anuncios Bluetooth llevan en abierto más datos. El Observatorio los lee
sin preguntar nada (`src/core/obs_meta.h`, lógica pura con su prueba `tests/test_obs_meta.c`):

| Dato | De dónde sale | Dónde se ve |
|---|---|---|
| Clientes conectados y ocupación del canal | elemento BSS Load de la baliza (no todos los routers lo emiten) | ficha, lista, resumen y barra bajo cada canal |
| Generación de Wi-Fi, anchura, flujos y país | elementos HT, VHT, HE, EHT y Country | ficha |
| Modelo, fabricante y nombre del aparato | WPS y elementos de Cisco y Aruba (en las balizas suele venir poco) | ficha |
| Fabricante de la radio | primer elemento de fabricante | ficha, si no hay otro |
| Tiempo encendido y reinicios | el reloj que lleva cada baliza; si vuelve a empezar, se apunta en el diario | ficha y diario |
| Huella del reloj | cuánto se adelanta o atrasa respecto al de nuestra tarjeta, en partes por millón | ficha |
| Dos emisores con la misma dirección | dos relojes distintos que se alternan | aviso en la ficha |
| Medidas de sensores | BTHome v2 sin cifrar, Ruuvi (formatos 3 y 5), telemetría Eddystone, batería | ficha y lista |
| Qué es un aparato sin nombre | servicios anunciados; tipo de mensaje de Apple; tipo de equipo de Microsoft | título, icono y ficha |
| Modelo de unos auriculares | Fast Pair, solo mientras se emparejan (número de 24 bits, sin tabla de nombres) | ficha |
| Identidad de una baliza | iBeacon (grupo y número) y Eddystone (enlace) | ficha |
| Solo LE o también clásico | banderas del anuncio | ficha |
| Cada cuánto se anuncia | el hueco más corto entre dos anuncios en 20 s | ficha |

Lo que llega y **no** se lee, a propósito: el estado de uso que emiten los móviles (bloqueado, en uso, conduciendo), que sería
vigilar a personas, y el identificador permanente de WPS, que deshace el anonimato de las direcciones aleatorias. Tampoco se ven los
sondeos de los móviles: harían falta el modo monitor y revelan las redes que cada uno recuerda.

Límites: el tiempo encendido es el del reloj de la radio, que en casi todos los routers arranca con el aparato; la huella del reloj
necesita medio minuto de balizas seguidas y no se ha medido aún con una tarjeta de verdad; el nivel de ruido de la tarjeta no se lee.

## Qué se puede medir y qué no

| | |
|---|---|
| Distancia | Se calcula con la intensidad (mediana de tres medidas y filtro de Kalman). Si el router dice con qué potencia emite (TPC Report), se usa. En interior, el error normal es del 50 al 100 %: por eso siempre sale su margen. Calibrar un emisor (decir a qué distancia está) lo mejora |
| Dirección | Un solo receptor no la sabe. Hasta medirla, el ángulo del radar no significa nada, y la ventana lo dice |
| Giro guiado | Se gira con el portátil en 8 pasos. El cuerpo tapa lo que queda detrás, y de comparar las 8 medidas sale la dirección aproximada. Si no está claro, no se inventa: queda con un «?» |
| Movimiento | Mira cuánto se agita la señal del propio router. Dice que algo se mueve, no qué ni dónde. Experimental |
| Recorrido | Se mide desde 3 puntos o más (mejor 5), diciendo cuántos metros se ha movido uno y sin girarse. Para cada emisor se busca el sitio que mejor explica lo oído desde todos, ajustando a la vez su potencia, que no se conoce. Sale su posición con su margen; si el margen es mayor que la distancia, no se sitúa. En la simulación, con 4 dB de sombra por camino, el error medio es de 1,5 m para lo que está a menos de 10 m; cuanto más separados los puntos, mejor |
| Móviles | Por Wi-Fi solo se oyen los routers. Por Bluetooth, casi todos cambian de dirección; los que además no dicen su nombre salen como «Anónimos» y un nombre puesto a uno se pierde |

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
6. Hacer un recorrido de 5 puntos separados 2 o 3 m y comparar la posición del router con la de verdad.
7. `bluetooth observa 20` y `bluetooth observa 20 nombres`: cuántos dicen su nombre de cada manera.
8. `wifi observa 20`: bajo cada red, lo que dice de sí misma (Wi-Fi, clientes, tiempo encendido, modelo). Comparar los clientes y el tiempo encendido de tu router con lo que diga su página de administración.
9. `bluetooth observa 30`: bajo cada aparato, qué es, sus medidas si es un sensor y cada cuánto se anuncia.

## Qué falta

- El recorrido en 3D (medir a otra altura) y guardar el plano con las escenas.
- La Raspberry Pi 5: su Wi-Fi todavía no alimenta el Observatorio.
- Micrófono (eco de un tono) y cámara, como sensores de apoyo.
