# Parche 604 — Permisos: cámara, micrófono, pantalla y archivos, con aviso en la barra

<!-- SOMA_604_PERMISOS -->

Sugerencia 11 de la valoración: «cámara, micrófono, red y carpetas, con un indicador en la barra cuando se usan».

## El cambio

- **Ajustes > Privacidad** (también `ajustes privacidad` y la orden `permisos`). Para cada recurso, un interruptor por cada uno de
  los tres que pueden pedirlo:
  - **las aplicaciones de SOMA**, lo que abres tú;
  - **el agente de IA**, lo que hace SOMA cuando se lo pides o por su cuenta;
  - **tus programas**: Python, C y JavaScript, procesos de ring 3 que ya iban por capacidades.

  Los recursos:
  - **cámara**, **micrófono** y **capturas y grabación de la pantalla**: se comprueban en `camera_start`, `micrec_record` y
    `micrec_monitor`, y `scrcap_shot`, `scrcap_shot_async` y `scrcap_start`;
  - **Mi unidad** y **memorias USB**, para tus programas: se comprueban en la llamada al sistema de archivos de Python y
    JavaScript.

  Por defecto todo está permitido, como antes. Quién pide algo se sabe por el hilo: si es el de un programa (`uproc`), si va en
  modo agente o, si no, es una aplicación. El agente no puede cambiar los permisos con la orden.
- **Indicador en la barra**, a la izquierda del monitor: una cámara verde, un micrófono naranja o una pantalla roja mientras se
  usan. Con el ratón encima dice qué está en uso; con un clic abre Privacidad. La página dice también qué está en uso ahora y el
  último uso denegado.
- La red de tus programas no se toca: ya no la tenían (es una capacidad que solo llevan los servicios aislados).

## Comprobado

- `tests/prueba_permisos_604.py` (nueva, QEMU con un pendrive de SOMA de verdad):
  - sin el permiso, un programa de Python no escribe en Mi unidad; con él, sí (se mira el pendrive desde fuera);
  - una captura de pantalla se niega sin permiso y funciona con él;
  - la orden `permisos` lo cuenta;
  - con el escritorio de verdad, al grabar la pantalla aparece el indicador rojo en la barra (5/5).
- Las pruebas de la geometría de la barra (`hz`) siguen bien. x86_64 y aarch64 compilan sin avisos. Necesita `make`.
