# Parche 437 — Red local (mapa de los equipos de la red)

## Qué hace
- `src/net/net.c`: **barrido ARP** (`arp_barrido_*`). Las respuestas se apuntan en una tabla aparte y solo si son de una IP a
  la que se ha preguntado en este barrido y van dirigidas a SOMA: la caché ARP y sus reglas de seguridad (parche 191) no cambian.
- `src/net/red_proto.c` (lógica pura, probada con datos hostiles): fabricantes por OUI, MAC privada, consulta y lectura de
  nombres (PTR por DNS o mDNS, NBSTAT de NetBIOS) con límites y punteros de compresión acotados, y la **clasificación**.
- `src/apps/red.c`: el hilo «red». 1) barrido ARP en dos pasadas y ráfagas cortas; 2) nombres: primero el DNS de la red (solo
  si el DNS es de la propia red: preguntar a un DNS de Internet por las IP de casa no sirve y las enseña fuera), luego mDNS al
  equipo y luego NetBIOS; 3) 20 puertos TCP conocidos (de 6 en 6, conexiones que se cierran en el acto) y el ping.
- `src/apps/red_gui.c`: la ventana (mapa, lista y ficha con acciones).
- Orbe (`ar_red`): «¿qué dispositivos hay en mi red?», «escanea mi red», «¿quién está conectado a mi wifi?» (barrido y
  resumen en una tabla) y «abre el mapa de la red». Terminal: `red escanea`, `red equipos`, `red mapa`, `red nombre <n> <nombre>`.
- Manifiesto del LCM `lcm/manifiestos/red_local.json` (para el próximo reentrenamiento).

## Pruebas
- `tests/test_red_437.c`: fabricantes, clasificación (por nombre, puertos, fabricante y MAC privada), rangos, nombres limpios,
  PTR con compresión y bucles de punteros, NBSTAT y 20 000 mensajes al azar.
- `tests/test_rutas_251.c`: 8 casos de `ar_red`.
- En QEMU (red de usuario con la puerta 192.168.1.2): encuentra los 4 equipos, el servicio web del 8000 de la puerta, abre su
  web en el navegador y guarda el nombre puesto a mano.

## Hace falta `make`
Sí.
