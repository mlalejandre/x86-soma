# Parche 446: red rápida (recepción TCP de 1 MiB, SACK y WiFi sin cuellos)

En el ThinkPad T480s las descargas se quedaban en unos 50 Mbit/s aunque la red diera mucho más. La causa principal no era la
tarjeta: era TCP. SOMA anunciaba una ventana de recepción de **64 KiB sin escala de ventana**, y un emisor no puede tener más de
una ventana en vuelo por cada viaje de ida y vuelta (RTT). Con 64 KiB:

| RTT | Límite con 64 KiB | Con 1 MiB (este parche) |
|-----|-------------------|-------------------------|
| 2 ms (red de casa) | 262 Mbit/s | sin límite práctico |
| 10 ms | 52 Mbit/s | 838 Mbit/s |
| 20 ms | 26 Mbit/s | 419 Mbit/s |
| 40 ms | 13 Mbit/s | 210 Mbit/s |

Los ~50 Mbit/s que se veían son justo 64 KiB a ~10 ms, el RTT típico de un servidor de Internet cercano. La WiFi tiene su propio
límite (sigue asociándose como 802.11a/g, máximo 54 Mbit/s en el aire); eso es el parche 447. Este parche quita el cuello de
TCP, que afecta a todas las interfaces (cable, WiFi, USB), y los cuellos del camino de recepción de la WiFi.

## TCP (`src/net/tcp.c`)

- **Escala de ventana (RFC 7323)**: el SYN ofrece escala 5 y la ventana de recepción es de **1 MiB** por conexión (se reserva al
  abrirla, del montón del núcleo; si no hay memoria, se usa la de 64 KiB de siempre). Si el otro extremo no contesta con escala
  (como el NAT de QEMU), la conexión sigue con 64 KiB, como antes.
- **SACK (RFC 2018)**: el SYN ofrece SACK. Lo que llega fuera de orden se guarda en su sitio en el anillo (hasta 4 tramos, el más
  reciente primero) y cada ACK lleva hasta 3 bloques SACK, así el servidor reenvía **solo lo que falta**. Antes se guardaba un
  único tramo y una pérdida en una ventana grande hacía reenviar casi todo.
- **ACK retrasado**: un ACK cada dos segmentos en orden (y en cuanto la pila se queda sin tramas que procesar), en vez de uno por
  segmento: la mitad de tramas de vuelta, que en WiFi cuestan tiempo de aire. Lo que llega fuera de orden se confirma al momento,
  como pide el RFC 5681.
- **Copias con `memcpy`** del anillo de recepción (antes byte a byte) y actualización de ventana solo cuando de verdad crece.
- **Envío**: evitación de congestión por encima de `ssthresh`, reenvío rápido con 3 ACK duplicados y recuperación NewReno; el RTO
  baja `ssthresh`. (Que `tcp_send` no espere a que se confirme todo es un cambio mayor que queda para más adelante.)
- `red` muestra una línea nueva: conexiones abiertas, cuántas con ventana de 1 MiB y con SACK, y segmentos fuera de orden,
  repetidos y reenvíos rápidos.

## La pila (`src/net/net.c`)

`net_wait_step` vaciaba **una** trama por llamada; ahora hasta 64 seguidas, y al quedarse sin tramas manda los ACK pendientes.

## WiFi Intel 8265 (`src/arch/x86_64/iwl.c`)

- **248 búferes de recepción** de 4 KiB en el anillo de la tarjeta (antes 64): a 300 Mbit/s, 64 búferes se llenaban en 2,5 ms
  y la tarjeta tiraba tramas si el hilo de red tardaba un poco. El anillo tiene 256 huecos; se dejan 8 libres para que nunca se
  llene del todo. Como 248 no divide a 256, cada hueco recuerda qué búfer lleva.
- **512 tramas** en la cola hacia la pila IP (antes 128; una ventana de 1 MiB son ~720 tramas). Si no hay 800 KB seguidos de
  memoria física, se queda en 128. `wifi tramas` dice cuántas hay de cuántas y cuántas veces se llenó.
- Copias y borrados con `memcpy`/`memset` en vez de bucles byte a byte.

## Cómo se ha probado

- `tests/test_tcp_446.c`: la pila TCP/IP **real** contra un servidor simulado con su red (ancho de banda, retardo, pérdidas en el
  enlace) y un emisor como el de Linux (arranque lento, SACK, reenvío rápido, NewReno, RTO), en tiempo simulado:
  - 400 Mbit/s y 20 ms de RTT: **~290 Mbit/s** (con 64 KiB serían ~26); el servidor llega a tener 1 MB en vuelo.
  - 0,05 % de pérdidas con 10 ms: las 4 tramas perdidas se reenvían **4 veces**, ni una más (SACK), ~170 Mbit/s.
  - 0,5 % de pérdidas, servidor sin escala de ventana (~24 Mbit/s, 64 KiB por viaje) y servidor sin SACK: todo llega entero.
  - Red de casa (100 Mbit/s, 2 ms): 96 Mbit/s. Menos de 0,7 ACK por segmento.
  - Cada byte de cada descarga se comprueba.
- `test_tcp_rx`, `test_tcp_send`, `test_tcp_reap`, `test_arp_191` y `fuzz_net` (20 000 iteraciones) siguen pasando.
- QEMU: el SYN sale con MSS 1460, escala 5 y SACK (comprobado en una captura); el NAT de QEMU solo contesta MSS y la descarga de
  20 MB sigue llegando entera (mismo CRC-32) por el camino de 64 KiB.

La WiFi del T480s solo se puede probar en el portátil: con este parche lo que se debería notar en Internet es que la descarga ya
no se para en ~50 Mbit/s **por TCP**; el siguiente techo es el de 802.11a/g, que quita el parche 447 (HT/VHT).

## Archivos

`src/net/tcp.c`, `src/net/tcp.h`, `src/net/net.c`, `src/arch/x86_64/iwl.c`, `src/agent/shell_sistema.c`, `tests/test_tcp_446.c`,
`tests/test_tcp_rx.c`, `Makefile`.
