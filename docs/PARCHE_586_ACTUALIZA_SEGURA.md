# Parche 586 — Actualizar sin miedo: la versión nueva a prueba y la vuelta a la anterior

<!-- SOMA_586_ACTUALIZA_SEGURA -->

Tercera sugerencia de la valoración del sistema: **actualizaciones con vuelta atrás**. Hasta ahora, grabar en el pendrive una
versión que no arrancaba dejaba el equipo sin SOMA hasta volver a grabar desde otro ordenador.

## El cambio

- **Al grabar una versión nueva** en un pendrive que ya tenía SOMA (`construyeimagen.py`, `tools/soma_disco.py`), la que había se
  guarda como `/EFI/SOMA/ANTERIOR.EFI` en la partición de arranque y la nueva **arranca a prueba**. El estado vive en
  `/EFI/SOMA/GRUBENV` (un bloque de entorno de GRUB de 4 KiB, `soma_prueba`):
  - `1` recién grabada → GRUB lo pone en `2` y arranca la nueva;
  - si SOMA llega al escritorio (cuando guarda el informe de arranque) lo deja en `0`: **confirmada**;
  - si en el siguiente arranque sigue en `2` (la nueva no llegó), GRUB lo pone en `3`, avisa en pantalla y **arranca la anterior**;
  - en `3`, el menú arranca por defecto la anterior; elegir «SOMA - Escritorio» vuelve a probar la nueva.
- Menú: nueva entrada **«SOMA - Versión anterior»** cuando existe.
- Antes de saltar a la anterior, GRUB marca `soma_cadena=1`; el GRUB de la anterior lo quita y arranca su propio SOMA sin volver a
  mirar el estado (sin esto, una anterior de esta misma versión saltaría a sí misma sin fin).
- Orden **`actualizacion`**: dice el estado; `actualizacion anterior` hace que el próximo arranque vaya a la anterior y
  `actualizacion nueva` vuelve a probar la nueva.
- Grabar la misma versión otra vez no cambia nada. En la ISO y en pendrives antiguos (sin `GRUBENV`), todo como siempre.
- Lo que no hace: **firmar** las versiones. Tiene sentido cuando haya un canal de actualizaciones que no sea grabar uno mismo el
  pendrive con su propia compilación; queda anotado para entonces.

## Comprobado

- `tests/prueba_actualiza_586.py` (nueva): QEMU con firmware UEFI (OVMF) arrancando desde un pendrive de SOMA por USB, grabado y
  actualizado con `tools/soma_disco.py`. Pendrive nuevo: estado 0 y sin anterior. Actualización a una versión rota (el mismo GRUB
  con un núcleo que no lo es): se guarda la anterior y queda en 1; el primer arranque no llega, se reinicia la máquina y GRUB vuelve
  solo a la anterior, que llega al escritorio (estado 3, y `actualizacion` lo dice). Actualización a una versión buena: arranca a
  prueba y SOMA la confirma al llegar al escritorio (estado 0). 9 de 9.
- Pruebas de `soma_disco.py` y de las unidades. Necesita `make` (y `make t480s-usb` para el pendrive).
