# Parche 679 — Varias Terminales con SOMA trabajando

<!-- SOMA_679_PESTANAS_VIVAS -->

Prueba: en una pestaña se le pide a SOMA un poema (tarda: el modelo piensa) y, mientras, en otra pestaña (Ctrl+T, 673) se le
pide otra cosa.

| Antes | Ahora |
|---|---|
| La otra pestaña enseñaba «SOMA: pensando · 14 s (Ctrl+C para parar)», que era de la primera | cada pestaña enseña solo lo suyo (`term_set_estado_en`, uno por sesión) |
| Ctrl+C en la otra pestaña paraba la misión de la primera | Ctrl+C para solo lo de la pestaña donde se pulsa |
| «SOMA sigue con la misión anterior: espera a que termine» (y había que volver a escribirlo) | «SOMA está con otra cosa: lo apunto y lo hace en cuanto acabe (aquí saldrá).» Al acabar, empieza sola: `(ahora: explícame qué es un archivo zip)` y la respuesta sale en esa pestaña |

- La cola de la Terminal (`term_mision`, `term_cola_tick` en `gui_agente.c`): hasta 8 peticiones, cada una con la sesión que
  la pidió; si esa pestaña se ha cerrado, se descarta. Es aparte de la cola del orbe (496), que tiene su propia interfaz.
- Lo que está en marcha se sigue viendo en su pestaña aunque esté detrás; la sugerencia atenuada, solo en la de delante.

Comprobado en QEMU (con el modelo de pruebas contestando a mano).
