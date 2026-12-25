# SOMA_1115_BANDA - conectarse al punto de acceso mas rapido, no al que mas se oye

Sale del informe del T480s con el 1114 (25-12, 20:25). Idealo baja a 5,6 s de motor y pintar ya cuesta 0,75 s, pero YouTube tardo 5,7 s en verse: su programa (2 MB) tardo 3,6 s en bajar. La tarjeta
recibia a 26-39 Mbit/s en 2,4 GHz con 20 MHz, y el mejor segundo de todas las webs fue de 1,8 MB. Ese es el techo ahora, no el motor.

## Que pasaba

Cuando una red tiene varios puntos (el mismo router en 2,4 y en 5 GHz, o repetidores), SOMA se conectaba al de **mas senal**. El de 2,4 GHz se oye casi siempre mejor, asi que ganaba siempre, aunque el
de 5 GHz fuera varias veces mas rapido. SOMA sabe usar 802.11ac a 80 MHz desde el 447, pero no llegaba a hacerlo.

## Que cambia

- Se elige por la **velocidad esperable** (`wifi_ap_mbps`): el ancho de canal y los flujos que se negociarian y la modulacion que aguanta esa senal segun la norma. En 2,4 GHz cuenta la mitad, porque se
  comparte con todo el vecindario. Ejemplo: 5 GHz a -66 dBm (175 Mbit/s) gana a 2,4 GHz a -55 (65); a -79, no.
- **Red de seguridad**: si el elegido falla se prueba el siguiente, como antes, y ademas el que ha fallado, o se ha perdido antes de un minuto, va detras de los demas durante diez.
- Los canales con radar (52 a 144) siguen los ultimos: el router puede tener que dejarlos de golpe.
- Si el punto que mas se oye es solo WPA3, se usa otro de la misma red que valga, en vez de dar error.
- `wifi banda auto|2|5|senal` lo cambia, lo guarda y vuelve a conectar. `senal` es lo de antes.
- `navegador diagnostico` y `wifi banda` dicen el canal y los demas puntos de tu red, con lo que se puede esperar de cada uno, tambien si el router llama de otra forma a la de 5 GHz.

## Pruebas

`tests/test_iwl_rx_447.c` (con el controlador de verdad: orden, castigos, los cuatro modos, seguridad, y el informe con poco sitio) y `tests/test_wifi_ht_447.c` (la velocidad crece con la senal y no pasa de
lo negociado). **Sin comprobar en el T480s**: QEMU no emula la tarjeta. Si el router no tiene 5 GHz, o va por un canal con radar, no cambia nada, y el informe lo dice.

## Lo que no hace

Ya conectado, no cambia de punto al moverse por la casa: solo al perder la conexion, como hasta ahora.
