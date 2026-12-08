# Parche 591 — Bluetooth (3): emparejamiento seguro y teclados con código

<!-- SOMA_591_BLUETOOTH_SC -->

Tercera parte del Bluetooth. La 590 emparejaba con el método antiguo («legacy») sin código. Muchos teclados recientes exigen
**LE Secure Connections** y que se teclee un **código de 6 cifras**: ahora se sabe hacer las dos cosas.

## El cambio

- **LE Secure Connections** (Core, Vol 3, Parte H, 2.3.5.6): intercambio de claves ECDH en P-256, confirmaciones con f4, la clave
  con f5 y la comprobación final con f6. Se pide siempre (con vinculación y protección contra intermediarios); si el dispositivo no
  lo sabe, se sigue con el método antiguo como antes.
- **Código de 6 cifras**: SOMA dice que tiene pantalla y nada para teclear. Con un ratón o unos auriculares sale «sin código» (Just
  Works); con un teclado (o algo que tenga teclas), SOMA elige el código y lo **enseña en pantalla y en la consola**: «Bluetooth:
  escribe 123456 en el teclado y pulsa Intro». Con Secure Connections son 20 vueltas, una por bit del código; con el método
  antiguo el código es la clave temporal.
- La clave que sale de Secure Connections (de f5) se guarda igual que las otras y sirve para reconectar (con EDIV y Rand a 0).
- **P-256**: `x509_p256_mul` reutiliza la aritmética que ya tenía `x509.c` para verificar firmas: doble y suma siempre, eligiendo
  sin saltos, y **comprueba que la clave del dispositivo esté en la curva** (si no, se rechaza: es el ataque de curva inválida).
  AES-CMAC y f4/f5/f6 en `bt_le.c`.
- L2CAP en LE ya **se trocea en paquetes de 27 bytes** (la clave pública mide 65) y los PDU de SMP van en una cola (pueden llegar
  dos seguidos).
- Sigue faltando: direcciones privadas que cambian (IRK) y los dispositivos clásicos.

## Comprobado

- `tests/test_bt_590.c` (ampliada): AES-CMAC con los vectores del RFC 4493, f4, f5 y f6 con los del Apéndice D de la
  especificación, la clave de depuración P-256 de SMP, ECDH en los dos sentidos y que se rechaza un punto fuera de la curva.
  20 comprobaciones.
- `tests/prueba_bluetooth_591.py` (nueva, QEMU): el adaptador falso lleva un ratón con Secure Connections sin código y un teclado
  con Secure Connections y código (su propio ECDH y f4/f5/f6 en Python, con la biblioteca `cryptography`). El código que sale por
  pantalla se «teclea» desde la prueba; se completan las 20 vueltas, se cifra con la clave de f5, llegan las teclas; al apagar y
  encender, los dos vuelven solos y cifran con su clave guardada. 12 de 12.
- `prueba_bluetooth_589` (13/13) y `_590` (12/12) siguen bien. x86_64 y aarch64 compilan sin avisos.
- Falta probarlo con dispositivos de verdad en el T480s. Necesita `make`.
