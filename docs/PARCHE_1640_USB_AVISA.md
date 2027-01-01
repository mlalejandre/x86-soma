# Parche 1640: el USB avisa

<!-- SOMA_1640_USB_AVISA -->

Va encima del 1639.

El controlador USB trabajaba sin interrupciones. Con un teclado o un ratón USB, un hilo miraba **500 veces por segundo** si había llegado algo. Y al leer o escribir en un disco USB, el hilo daba vueltas con el núcleo 0 al máximo hasta que el disco contestaba.

Ahora el controlador avisa. Despertares por segundo con el escritorio quieto, en QEMU, con teclado y ratón USB:

| Hilo | Antes | Ahora |
|---|---|---|
| Teclado y ratón USB (`usbd`) | 496 | 10 |
| Sonido, sin sonar nada (`audiod`) | 40 | 1 |
| Todos | 574 | 37 |

Lo del sonido es aparte: ese hilo se despertaba aunque nadie lo usara. Ahora duerme hasta que alguien abre el audio.

Y otra cosa del sonido: al arrancar, el escritorio se preparaba en un solo turno largo y, si algo sonaba en ese momento, se cortaba. Ahora cede entre paso y paso. Reproduciendo un vídeo durante el arranque en QEMU, el sonido se cortaba en 8 de 10 veces; ahora, en ninguna.

## Aparatos en direcciones muy altas

Algunos firmwares ponen los registros de los aparatos por encima de 512 GiB, justo donde SOMA tiene la zona de los programas. Con sondeo no se notaba. Una interrupción, en cambio, puede llegar con un programa en marcha, y ahí esos registros no están: pánico. Ahora van en una zona propia del núcleo (`src/arch/x86_64/mmio_alto.h`), que está siempre. También los de las tarjetas de red, el sonido y los NVMe.

El T480s no llega a esas direcciones: en él no cambia nada.

## Si un controlador no avisa bien

No se fía hasta verlo. Las órdenes de la puesta en marcha sirven de prueba: si seis seguidas llegan con su aviso, se usa. Si más tarde llega algo sin aviso tres veces seguidas, vuelve a preguntar como antes, para siempre. Lo peor que puede pasar es perder la mejora.

- `irq` dice cuántos avisos ha habido y si están en marcha, a prueba o descartados.
- `soma.usb_avisa=off` en GRUB los quita.
- La Raspberry Pi sigue igual: comparte el controlador, pero sin esto.

## Pruebas

- `tests/test_irq_espera_1640.c`: cuándo se fía y cuándo deja de hacerlo.
- `tests/prueba_diag_1633.py`: fue la que encontró lo de las direcciones altas.
- `tests/prueba_avisos_1640.py`, en QEMU: teclado, ratón y disco USB a la vez.
- `tests/prueba_usb_fluido_868.py`: escribir 32 MiB en el pendrive sin parar al resto.
