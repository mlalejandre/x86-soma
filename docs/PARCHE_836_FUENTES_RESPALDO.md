# Parche 836: las fuentes siempre en el módulo de arranque; el disco, solo de respaldo

Marcas: `SOMA_836_FUENTES_RESPALDO` y `SOMA_836_FUENTES_ARM`.

## El problema

Desde el 607, en x86_64 las fuentes de SOMA (`src_ls`, `src_cat`, `src_grep`, el agente) llegan en un módulo que GRUB carga
junto al núcleo (`fuentes.srcfs`), sin más límite que la RAM. La región de 4 MiB del disco (SRCFS), fija y pegada a BIGFS,
seguía ahí como copia, y `test_srcfs_pack` exigía que todo el código cupiera también en ella. Con el Deconstructor (779) y con el
navegador (833) dejó de caber, y dos veces se salió del paso sacando archivos a `SRCFS_LOW_PRIORITY`. Agrandar la región
obligaría a mover BIGFS en todos los discos y pendrives ya grabados.

Al revisarlo apareció algo peor: **en aarch64 no había módulo**. No hay GRUB: QEMU arranca con `-kernel` y la Pi 5 con su
firmware. Las fuentes salían solo de la región, y ya le faltaban 46 archivos de código: todo el Deconstructor y varios
programas de ring 3, entre ellos `websvc.c`.

## Lo que cambia

- **aarch64 también recibe el módulo**, en una dirección fija de cada plataforma (`SOMA_SRCFS_MOD_ADDR`, `platform.h`):
  - **QEMU virt**: `-device loader,file=build/aarch64/fuentes.srcfs,addr=0x4F000000,force-raw=on`. Son los últimos 16 MiB de
    256 MiB, la RAM más pequeña con que se arranca. Lo pasan `ejecutar.py`, `tools/prueba_aarch64.py` y `tools/boot_smoke.py`.
  - **Pi 5**: `config.txt` lleva `initramfs fuentes.srcfs 0x30000000`, fuera de la reserva de marcos, y
    `tools/pi5/pi5.py sd` copia `fuentes.srcfs` a la tarjeta. **Sin probar en la placa.**
  - El núcleo (`srcfs_temprano`, llamado desde `kernel.c` justo después de crear el montón y antes de las pilas de los hilos) lo
    copia al montón si ve la cabecera `SRCFSv04`. Si no hay módulo, esa RAM tiene cualquier cosa y no se reconoce.
  - Para poder copiarlo, el módulo dice su longitud total en el byte 28 de la cabecera. Los módulos de antes tienen ahí un 0, y
    x86_64 ni lo mira.
- **La región del disco pasa a ser un respaldo «lo que quepa».** Ya no se exige que quepa todo el código. Salen de
  `SRCFS_LOW_PRIORITY` el Deconstructor (779) y el navegador (833), que estaban ahí solo para que cupiera lo demás.
- **`test_srcfs_pack`** exige ahora:
  - que el módulo lleve **todas** las fuentes de cada arquitectura;
  - que llegue en **todos** los arranques: cada entrada de GRUB que arranca el núcleo (ISO y T480s), la ISO, la del T480s y el
    pendrive (`BOOTX64.EFI`), QEMU aarch64 y la Pi 5;
  - que el respaldo no se salga de su región.

  Esto último se mira donde acaba de verdad el último bloque. La cuenta de antes sumaba mal los bloques y, con la región llena,
  daba «-6 KiB libres» cuando quedaban 2 KiB.

## Pruebas

- `tests/test_srcfs_pack.py` (en `make test`): 42 comprobaciones.
- `tools/prueba_aarch64.py` tiene una orden nueva, `src_cat apps/deco_gb.c`. Ese archivo ya no está en la región del disco y
  la prueba arranca con un disco vacío, así que solo puede salir del módulo. En QEMU: «ok».
