# Parche 615 — Batería en la barra y avisos de batería baja

<!-- SOMA_615_BATERIA -->

Segunda de las tareas finales. En un portátil, la barra enseña la batería junto a la red y la hora, avisa cuando se acaba y deja
cambiar el modo de energía.

## Cómo se ve

- **En la barra**, entre la red y la hora: una pila con su nivel y el porcentaje. Solo aparece si hay batería, así que en un PC de
  sobremesa o en el emulador no ocupa sitio.
  - blanca normalmente; **ámbar** al 20 % o menos; **roja** al 10 % o menos;
  - **verde con un rayo** cuando está enchufado y cargando.
- **Al pasar el ratón**: «Batería: 64 % · quedan 2 h 10 min», o «llena en 40 min» si está cargando.
- **Un clic** abre su cajón con:
  - la carga en grande y el estado (cargando, enchufado, cargada, con batería) con el tiempo;
  - el **modo de energía**: Rendimiento, Equilibrado o Ahorro. Es el mismo que la orden `energia` y se guarda en
    `/etc/energia.conf`.

## Avisos

| Cuándo | Aviso |
|---|---|
| Descargando, al 20 % | «Batería baja (N %): conecta el cargador pronto» |
| Descargando, al 10 % | «Batería muy baja (N %): conecta el cargador» (urgente: sale aunque esté «no molestar») |
| Descargando, al 5 % | «Batería casi agotada (N %): guarda lo que estés haciendo y conecta el cargador ya» (urgente) |
| Cargando, al llegar al 100 % | «Batería cargada» |

Todos quedan en el centro de avisos. Cada uno sale una vez y se rearma si la carga sube unos puntos o se enchufa el cargador, así
que no se repiten aunque el porcentaje oscile. Los avisos los da el hilo del ACPI (cada 10 s o al cambiar algo), no el dibujo del
escritorio.

## Para probarlo sin portátil

`bateria simula N [cargando|enchufado]` finge una batería al N % y `bateria simula no` la quita. El agente no puede usarlo.

## Pruebas

- `tests/test_bateria_615.c` (en `make test`): cuándo avisa, que no repite, que se rearma, la carga completa y los colores.
- `tests/test_hz_geom_471.c`: la barra con batería y sin ella, en todas las resoluciones.
- `tests/prueba_bateria_615.py` (QEMU), con la batería simulada:
  - sin batería no aparece; al 18 % la pila es ámbar, al 9 % roja, y cargando lleva el rayo;
  - salen los tres avisos, y no más, y quedan en el centro de avisos;
  - un clic abre el cajón.
