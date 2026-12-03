# Parche 447: WiFi 802.11n/ac en el ThinkPad (Intel 8265)

Hasta ahora SOMA se asociaba como una estación **802.11a/g**: sin HT, sin VHT y sin QoS. El AP le enviaba como mucho a
54 Mbit/s en el aire (unos 25-30 Mbit/s de datos de verdad), una trama cada vez. El parche 446 quitó el límite de TCP; este
quita el de la radio.

## Qué cambia

- **Asociación con 802.11n/ac** si el AP los anuncia junto con WMM (802.11n exige QoS). En la petición de asociación van las
  capacidades HT (LDPC, SGI, recibir STBC, 20/40 MHz en 5 GHz, MCS 0-15), VHT en 5 GHz (MCS 0-9 en 1 o 2 flujos, SGI a 80 MHz) y
  el elemento WMM. En 2,4 GHz, siempre 20 MHz.
- **Canal ancho**: el contexto PHY de la tarjeta se pone a 20, 40 u 80 MHz según la operación HT/VHT del AP, con la posición del
  canal primario dentro del canal ancho (como `iwl_mvm_get_ctrl_pos`). Un AP de 160 MHz se usa a 80. Si la tarjeta no acepta el
  canal ancho, se usa 20 MHz.
- **Firmware**: el contexto MAC lleva las banderas de QoS (EDCA del AP, TGn) y la protección HT; la estación del AP, el ancho,
  MIMO y el tamaño de A-MPDU (`ADD_STA` como `iwl_mvm_sta_send_to_fw`).
- **Block Ack (A-MPDU)**: cuando el AP pide una sesión (ADDBA), se abre en la tarjeta (`ADD_STA` con `add_immediate_ba_tid`,
  como `iwl_mvm_sta_rx_agg`) para que conteste con Block Ack, y se acepta. Cada TID con sesión tiene un **búfer de reordenación**
  de 64 tramas (como `ieee80211_sta_manage_reorder_buf` de mac80211): las tramas de un A-MPDU que llegan desordenadas (porque se
  reenvió alguna) salen en orden; si falta una más de 100 ms, se da por perdida. También se atienden Block Ack Request y DELBA.
- **A-MSDU**: varias tramas Ethernet dentro de una 802.11 se separan. Se tira entero un A-MSDU mal formado o con la primera
  dirección igual a una cabecera LLC (el ataque de A-MSDU inyectado, CVE-2020-24588).
- **Contador de repetición (PN) por TID**, como pide 802.11: con QoS cada TID lleva su numeración y antes se habrían tirado tramas
  buenas. El búfer de descifrado pasa de 1700 a 4096 bytes (un A-MSDU llega a 3839) y lo que no cabe se tira sin desbordar.
- **Envío** de datos en HT MCS 0-7 (un flujo, 20 MHz: hasta 65 Mbit/s en el aire) con la misma escalera que antes (sube tras 20
  envíos buenos, baja con cada fallo). La gestión y EAPOL siguen en 11a/g.
- Si el AP **rechaza** la asociación con HT (o no contesta), el siguiente intento con ese AP es sin HT.

## Cómo verlo en el T480s

`wifi` muestra una línea nueva, por ejemplo:

```
  802.11ac a 80 MHz, 2 flujos | recibiendo a 866 Mbit/s (VHT MCS 9 x2 80 MHz SGI)
  Block Ack: 1 sesiones (pedidas 1, rechazadas 0, cerradas 0) | descartadas al reordenar 3, esperas agotadas 0, BAR 2 | A-MSDU 0
```

«recibiendo a» es la velocidad en el aire de la última trama de datos que mandó el AP (cambia con la distancia y el ruido); Ajustes
muestra esa misma si es mayor que la de envío. `wifi registro` dice con qué ancho se asoció y cada sesión de Block Ack.

**Si algo va mal** (no conecta, se corta o va más lento que antes): `wifi ht off` y volver a conectar deja la WiFi exactamente
como antes de este parche (11a/g). Se guarda en `/etc/wifi_ht.conf`; `wifi ht on` lo vuelve a activar.

## Lo que no hace (todavía)

- Enviar con A-MPDU, a 40/80 MHz o con 2 flujos: la subida queda en HT 20 MHz de un flujo (hasta 65 Mbit/s en el aire). Para
  descargar es lo de menos: lo que llega del AP sí va a 80 MHz y 2 flujos.
- Seguir cambios de ancho del AP después de asociarse, ahorro de energía SMPS, beamforming.

## Cómo se ha probado

No hay emulador de la 8265: la asociación con la tarjeta de verdad solo se puede probar en el portátil. Lo demás, en el anfitrión:

- `tests/test_wifi_ht_447.c` (77 comprobaciones): lectura de los elementos del AP y lo que se negocia (80 MHz con el primario en
  cada posición, 40 MHz arriba y abajo, 160 al estilo antiguo, 2,4 GHz, sin WMM, `wifi ht off`, EDCA del AP); los elementos de la
  petición de asociación (y que se leen igual que los de un AP); ADDBA/DELBA; la reordenación con miles de tramas desordenadas,
  repetidas, perdidas, con el número de secuencia dando la vuelta y respetando la ventana del AP; A-MSDU con basura aleatoria;
  las velocidades de `rate_n_flags`.
- `tests/test_iwl_rx_447.c` (32 comprobaciones): **el driver entero** (`iwl.c`) con las tramas entrando como las entrega el
  firmware (`REPLY_RX_MPDU`): balizas, PN por TID, un A-MPDU desordenado que sale en orden y pasa el PN (sin reordenar se habría
  tirado la mitad), Block Ack Request de 20 bytes, espera agotada, A-MSDU de 3 y de 3800 bytes, A-MSDU inyectado, ADDBA y DELBA,
  la velocidad de RX_PHY y las tasas de envío. Con AddressSanitizer.
- Núcleo x86_64 y aarch64 con `-Werror`; la comprobación con clang.

## Archivos

`src/drivers/wifi_ht.c` y `.h` (nuevos), `src/arch/x86_64/iwl.c`, `src/arch/x86_64/iwl.h`, `tests/test_wifi_ht_447.c`,
`tests/test_iwl_rx_447.c`, `Makefile`.
