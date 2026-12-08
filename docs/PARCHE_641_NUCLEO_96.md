# Parche 641 — Más sitio para el núcleo x86_64 (zona baja de 96 MiB)

<!-- SOMA_641_NUCLEO_96 -->

En el 640 la imagen del núcleo x86_64 llegó al 89 % de sus 46 MiB, y la CI falla desde el 90 %. Este parche amplía la zona baja
reservada de 48 a 96 MiB. La imagen puede crecer ahora hasta 94 MiB: hoy ocupa el 43,6 % y quedan 53 MiB de margen.
**Necesita `make`.**

## Qué es la zona baja

El núcleo se carga en 1 MiB. La zona baja va de ahí hasta `PMMC_LOWER`; el gestor de memoria (PMM) la aparta al arrancar y nunca la
entrega. Dentro van la imagen del núcleo (código, datos y bss) y, en la siguiente frontera de 2 MiB, la virtqueue. Ya se había
ampliado otras veces: 16 MiB (202), 32 MiB y 48 MiB (282).

| | Antes | Ahora |
|---|---|---|
| `PMMC_LOWER` (`src/arch/x86_64/pmm_core.h`) | 48 MiB | 96 MiB |
| Tope de la imagen (`linker_x86_64.ld`, lo vigila `size-check`) | `0x02E00000` (46 MiB) | `0x05E00000` (94 MiB) |
| Tope de la virtqueue | `0x03000000` | `0x06000000` |

## Por qué es seguro

- **El arranque** proyecta por identidad el primer GiB entero, así que la imagen cabe proyectada hasta 94 MiB.
- **Los módulos de GRUB** (las fuentes del 607) ya se marcaban como reservados estuvieran donde estuvieran.
- **El T480s**, según su mapa de memoria real (el de `tests/test_pmm_157.c`), tiene RAM continua de 1 MiB a 1,9 GiB: los 96 MiB
  están libres.
- **QEMU con OVMF** (UEFI) arranca hasta `[SOMA ready]` con 2 GiB y con 512 MiB. Con 256 MiB, `boot-smoke` también arranca.
- **El coste** son 48 MiB más apartados para siempre: menos del 0,3 % de la RAM del T480s. Por eso no se sube más de lo necesario.

Si un PC tuviera ocupada por el firmware la memoria entre 48 y 94 MiB, GRUB no podría cargar el núcleo y lo diría al arrancar. En
el T480s y en QEMU no pasa.

## Pruebas que cambian

- **`tests/test_size_check_310.py`:** el límite que lee del enlazador es ahora `0x05E00000`.
- **`tests/test_pmm_157.c`:** la región «corrupta» de la prueba mide 160 MiB, para que quede RAM por encima de la zona baja.
- **`tools/soak_check.py`:** la prueba larga fallaba alguna vez sin que hubiera fuga. Una caché del navegador (4,4 MiB) puede quedarse
  hasta cuatro rondas seguidas, y con solo dos rondas de cada lado caía entera al final. Ahora compara el mínimo de la primera mitad
  de la segunda mitad con el de su última mitad, y la CI hace 20 rondas (antes 12). Una fuga de verdad se sigue viendo igual.
  `tests/test_soak_393.py` comprueba los dos casos: la caché larga no es fuga y 120 KiB por ronda sí lo es.

## Comprobado

| Paso | Resultado |
|---|---|
| `make ARCH=x86_64` | sin avisos |
| `size-check SIZE_FALLAR=90` | 43,6 % (41,0 de 94,0 MiB) |
| `boot-smoke` (256 MiB) | arranca en 4,5 s |
| QEMU con OVMF (UEFI), 2 GiB y 512 MiB | llega a `[SOMA ready]` |
| `sbx-check`, `cpu-matrix`, `idle-check` y `fault-check` | bien |
| `soak-check` (20 rondas) | bien, en todas las repeticiones |
| `test_size_check_310`, `test_pmm_157` y `test_soak_393` | bien |
| Presentaciones en QEMU (639) | 17 de 17 |

## Lo siguiente

Este parche da margen, pero la imagen seguirá creciendo con cada programa de ring 3 que lleva dentro. El siguiente paso saca esos
programas y los datos grandes (unos 14 MiB) a un módulo de arranque, como el 607 hizo con las fuentes.
