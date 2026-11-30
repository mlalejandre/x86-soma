# Parche 401 · Primeros pasos: la red

**Hace falta `make`.** Requiere el 400.

```
python3 parche_401_primeros_red.py
python3 parche_401_primeros_red.py --comprobar
```

## Qué añade

Un paso al asistente, entre **Teclado** y **Contraseña**: «Conexión a internet».

- **Estado** (arriba): cable, móvil por USB o WiFi (con el nombre de la red) y la IP. El punto es verde si hay enlace e
  IP, ámbar mientras se conecta y gris sin conexión. Se actualiza solo (cada 0,7 s mientras se está en el paso).
- **Redes WiFi** (x86_64 con la tarjeta Intel del T480s): hasta 5, una por nombre (la de mejor señal), de mejor a peor, con
  barras de señal y «abierta», el tipo de seguridad, «guardada» o «conectada».
  - Flechas arriba y abajo para elegir, Intro para conectar. Un clic en una red también conecta.
  - Si la red pide clave y no está guardada, aparece el campo de la clave (puntos). Intro conecta y Esc vuelve a la lista
    sin salir del asistente.
  - La conexión es la misma que la de Ajustes > Redes (`iwl_wifi_request_connect`, se guarda).
  - Con conexión, Intro pasa al paso siguiente. Mientras no la hay, busca redes otra vez cada 15 s.
- **Sin tarjeta WiFi** (QEMU) lo dice y se puede seguir con el cable. **En la Pi** remite a la orden `wifi`.
- El **resumen** añade la fila «Red» (en ámbar si no hay conexión).

La clave escrita se borra de la memoria en cuanto se pide la conexión, al salir del paso y al cerrar el asistente.

## Pruebas

- `tests/test_primeros_401.c`: el orden de los pasos, la lista (una fila por nombre con la mejor señal, nombres vacíos
  fuera, «Casa» y «Casa_5G» distintas, con la lista llena quedan las mejores), las barras y que las filas caben.
- En QEMU: el paso muestra «Cable · IP 10.0.2.15» en verde y el aviso de que no hay WiFi; el resumen incluye la red.
- La lista y la conexión de verdad hay que probarlas en el T480s.
