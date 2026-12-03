# Parche 450: explorar la red ya no frena el sistema

Mientras la aplicación **Red local** (o `red escanea`) buscaba los equipos conectados, todo SOMA iba a tirones: el navegador no
cargaba, el correo y las noticias se quedaban esperando, el orbe tardaba en contestar.

## La causa

Los clientes de red del núcleo (el DNS, abrir una conexión TCP, el ping, el agente, y las llamadas de los servicios aislados que
usan el navegador, el correo y las noticias) se turnan con un cerrojo, `net_client_lock`. El explorador lo tomaba y **lo tenía
durante cada espera**:

- probando puertos: 900 ms por cada tanda de 6 puertos (y la mayoría de los equipos no contestan en casi ninguno);
- preguntando nombres: hasta 400 ms por el DNS del router, 300 ms por mDNS y 300 ms por NetBIOS, por equipo;
- el ping: hasta 600 ms por equipo (con un «Reply from» en la consola por cada uno).

Medido con la prueba nueva (14 equipos que apenas contestan): el cerrojo estaba tomado **63 de los 74 segundos** del barrido, con
esperas de hasta 908 ms seguidos, y otro cliente podía esperar más de 15 segundos a que se lo dejara.

## Qué cambia

- **Puertos**: el cerrojo solo para abrir las conexiones (como ya hacen las llamadas al sistema de los servicios); la espera de
  respuesta y el cierre, sin él.
- **Nombres**: el cerrojo para abrir el puerto UDP, enviar la pregunta y cerrarlo; la respuesta se espera sin él.
- **Ping** (`icmp_ping`, para todos): el cerrojo solo para enviar; la respuesta se espera sin él. Las respuestas se guardan en una
  pequeña lista (número de secuencia y quién contesta), así dos pings a la vez no se pisan. El del explorador ya no escribe en la
  consola (`icmp_ping_ex` con `quiet`); la orden `ping` sigue igual.

Con la misma prueba: el cerrojo se tiene **0 ms** seguidos en tiempo simulado (solo lo que tarda en enviar) y otro cliente lo
consigue siempre al momento. El barrido encuentra lo mismo que antes (equipos, nombres por DNS y mDNS, puertos abiertos, ping) y
tarda lo mismo.

## Cómo se ha probado

- `tests/test_red_450.c`: el explorador de verdad (`src/apps/red.c`) contra una red simulada en tiempo simulado, midiendo el
  cerrojo y con otro cliente pidiéndolo cada 50 ms. Con el `red.c` de antes da los 63 s y los 908 ms de arriba; con el nuevo, 0.
  También comprueba que no se queda ningún puerto UDP ni conexión TCP abierta y que el ping del barrido no escribe en la consola.
- `test_tcp_rx`, `test_tcp_446`, `test_arp_191` (que compilan `ip.c`).
- QEMU: `ping 192.168.1.2` contesta igual que antes; `red escanea` encuentra los cuatro equipos de la red de QEMU.
- Núcleo x86_64 y aarch64 con `-Werror`.

## Archivos

`src/apps/red.c`, `src/net/ip.c`, `src/net/ip.h`, `tests/test_red_450.c`, `Makefile`.
