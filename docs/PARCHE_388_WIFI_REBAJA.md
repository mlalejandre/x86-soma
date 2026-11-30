# Parche 388 · WiFi: una red con clave no se rebaja a abierta

**Hace falta `make`** (cambian `src/arch/x86_64/iwl.c` y `src/arch/aarch64/wifi.c`). Requiere el 387.

```
python3 parche_388_wifi_rebaja.py
python3 parche_388_wifi_rebaja.py --comprobar
```

Para quitarlo: `python3 parche_388_wifi_rebaja.py --revertir`.

## El problema

Punto 3 de la auditoría. Al conectar a una red por su nombre, el T480s elegía el punto de acceso con mejor señal entre los que
anunciaban ese nombre, **fuera cual fuera su seguridad**. Si la red de casa (WPA2) estaba guardada y aparecía un punto de acceso
con el mismo nombre pero **abierto** (basta un móvil), SOMA no usaba la clave y se conectaba sin cifrar a la red del atacante. La
conexión automática lo hacía sola cada 30 segundos. Desde ahí el atacante ve y cambia todo lo que no va por TLS: el DNS, el
servidor del LLM local, el panel web, y puede mandar a SOMA a sus servidores.

En la Pi 5 pasaba algo parecido al conectar con contraseña: si el escaneo veía la red abierta, se conectaba abierta y la
contraseña no se usaba.

## Qué cambia

La regla es la de wpa_supplicant y Android: **si se espera clave** (el usuario la ha escrito o la red guardada tiene la suya),
**un punto de acceso abierto con ese nombre no sirve**.

* `src/core/wifi_politica.h` (nuevo): `wifi_espera_clave` y `wifi_ap_valido`, funciones puras.
* T480s (`iwl.c`):
  * los candidatos abiertos se descartan cuando se espera clave;
  * si el de mejor señal era abierto, se usa el mejor cifrado;
  * si no queda ninguno cifrado, no se conecta y `wifi` dice por qué;
  * la conexión automática tampoco elige un abierto para una red guardada con clave.
* Pi 5 (`wifi.c`): con contraseña se prefiere el punto de acceso cifrado del escaneo, y si solo hay uno abierto no se conecta.

Las redes abiertas de verdad (guardadas como abiertas, o sin contraseña) se conectan igual que antes.

## Pruebas

* `tests/test_wifi_politica_388.c` (en `make test`): la regla, cuándo se espera clave y el ataque (red de casa a -60 dBm y la falsa
  abierta a -30 dBm: se elige la de casa; con solo la falsa, ninguna).
* `iwl.c`, `wifi.c` compilan con `-Werror` (gcc 13 y 14, clang y el cruzado de aarch64); `make ci`, las dos arquitecturas y
  `boot-smoke`.
* No se ha probado con un punto de acceso falso real (aquí no hay tarjeta WiFi): si puedes, monta uno abierto con el nombre de tu
  red y mira que `wifi` dice «se anuncia ABIERTA: no se conecta».
