# Parche 977: las webs pueden cifrar y firmar (crypto.subtle completo)

<!-- SOMA_977_CRIPTO -->

## Cuánto tarda

En el banco de pruebas, no en SOMA: PBKDF2 con 600 000 vueltas, 0,6 s; cifrar 1 MB con AES‑GCM, 29 ms; crear una clave RSA de 2048 bits, 0,2 s.

## Límites

- Las cuentas se hacen en el momento: mientras duran, la página espera.
- AES usa tablas: no está protegido frente a quien pueda medir tiempos dentro de la misma máquina.
- RSA, hasta 4096 bits.
