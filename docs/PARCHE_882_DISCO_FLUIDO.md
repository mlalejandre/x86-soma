# Parche 882 — Escribir en el disco del sistema sin parar el escritorio

<!-- SOMA_882_DISCO_FLUIDO -->

El 868 arregló el pendrive: la espera de cada transferencia USB cede la CPU. Faltaba el resto de discos y el propio sistema de
archivos.

## Cómo se ha medido

`planificador disco [MiB]` es nueva, como `planificador usb` del 868 pero con `vfs_write` en el disco del sistema. Un hilo normal
escribe un archivo grande mientras un hilo interactivo duerme 3 ms una y otra vez y mide cuánto llega tarde.

En QEMU, con el disco virtio, 16 MiB:

| | retraso máximo del hilo interactivo | rodajas cedidas | escritura |
|---|---|---|---|
| antes | **242 ms** (toda la escritura) | 0 | 124–201 ms |
| solo con el driver cediendo | 85–128 ms | 6–25 | igual |
| con el parche | **7–27 ms** | 17–48 | 100–230 ms |

Los ~80 ms que quedaban con solo el driver eran la copia de los 16 MiB a la memoria del VFS, hecha de una vez. En un equipo real
esa copia son unos pocos ms; QEMU sin aceleración la hace mucho más lenta.

## El arreglo

- **`arch_puede_ceder()`** (`arch.h`, x86_64 y aarch64): las interrupciones están activas, así que se puede ceder la CPU. Es lo
  mismo que `xhci_puede_ceder` del 868, ahora para todos.
- **virtio-blk**: la espera de cada petición y el paso entre trozos llaman a `thread_preempt_point` (cede solo si se acabó la
  rodaja o despierta un hilo interactivo). `blk_mutex` ya protegía la cola y el búfer.
- **NVMe y AHCI**: la espera de cada orden de datos cede igual. Hacía falta un cerrojo (cola y búfer DMA únicos): quien llega
  espera durmiendo, y sin poder ceder (interrupciones desactivadas) falla con tiempo agotado. Las órdenes de arranque (identificar,
  cola de administración) no ceden.
- **VFS** (`fs.c`): los datos de un archivo se copian a trozos de 1 MiB (`vfs_copia`), cediendo entre uno y otro. `vfs_mutex`
  duerme: ceder con él tomado no bloquea a quien no lo necesita.

## Pruebas

- `tests/prueba_disco_fluido_882.py` (nueva): tres escrituras de 16 MiB; retraso máximo ≤ 60 ms. Ahora: 27, 9 y 7 ms.
- `tests/prueba_usb_fluido_868.py`: máximo 9 ms.
- `nvme test` y `ahci test` en QEMU (discos con firma SOMANVME y SOMASATA): autotest de E/S correcto.
- Compila en aarch64 con WERROR. `make ci-nucleo`, `github_check.py` y `make test-rapido`.
