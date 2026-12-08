# Parche 638 — La pantalla táctil ELAN del T480s

<!-- SOMA_638_TACTIL_ELAN -->

Segundo arreglo de la pantalla táctil, con lo que contó `tactil descriptor` en un T480s de verdad. **Necesita `make`.**

## Qué decía la pantalla

- **Pantalla:** ELAN `04f3:2398`, no la Melfas/LG que se esperaba.
- **Informes:** 10 dedos por informe, cada dedo de 11 bytes, más el tiempo y la cuenta. Son **116 bytes por informe**, y los
  paquetes del USB son de 64.
- **Lo que llegaba:** 692 informes, todos partidos. La mitad eran «cortos»: los primeros 64 bytes, con el número de informe pero
  sin el final. La otra mitad eran «de otros informes»: los 52 bytes que faltaban, sin número delante. Ninguno se pudo leer, así
  que no había toques.

## Por qué

SOMA pedía al controlador USB (xHCI) un paquete cada vez: tantos bytes como el tamaño máximo de paquete del endpoint, 64. Un
teclado o un ratón caben en un paquete, pero un informe de 10 dedos no.

## Qué cambia

- **El informe entero.** Para una pantalla táctil, cada transferencia pide el informe más largo que puede mandar, redondeado a
  paquetes enteros (128 bytes en la ELAN, hasta 1 KB). El controlador junta los paquetes y acaba la transferencia en el paquete
  corto, como hacen Windows y Linux.
- El informe se copia entero, no solo los primeros 64 bytes.

## Pruebas

- **En el ordenador:** `tests/test_tactil_637.c` lleva ahora el descriptor de la ELAN, copiado de la foto (945 bytes):
  - 10 dedos y 115 bytes por informe;
  - las posiciones de cada campo;
  - medio informe no vale;
  - el informe entero pone el dedo en su sitio.
- **En QEMU:** la pantalla de mentira (`tests/tactil_falso.py`) se puede presentar ahora como esta ELAN, con el mismo descriptor
  y los mismos informes de 116 bytes. En `tests/prueba_tactil_637.py`:
  - llegan enteros (ni cortos ni partidos);
  - un toque abre el centro de avisos.
- **Lo de antes:** `prueba_tactil_617.py` sigue bien.

## Límites

QEMU no junta paquetes de interrupción como un controlador de verdad, así que la prueba le pasa el informe de una vez. Lo que
cambia en SOMA es que la transferencia tiene el tamaño del informe entero. Hay que confirmarlo en el T480s: si funciona, en
`tactil` deberían salir informes «de dedos» y 0 cortos.
