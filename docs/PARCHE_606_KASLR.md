# Parche 606 — Direcciones del núcleo al azar y páginas de guarda

<!-- SOMA_606_KASLR -->

Sugerencia 10 de la valoración. Las direcciones del núcleo eran las mismas en cada arranque: quien aprovechara un fallo sabía de
antemano dónde estaban los datos.

## Qué cambia

- **Montón del núcleo en un sitio distinto en cada arranque** (x86_64): antes siempre empezaba en 256 GiB; ahora en 256 GiB más
  un múltiplo de 2 MiB al azar dentro de 4 GiB (2048 posiciones). El azar sale de `RDRAND` si la CPU lo tiene y, si no, del
  contador de ciclos. Todo lo que vive en el montón (ventanas, procesos, búferes de red, claves en memoria) cambia de sitio.
  La comprobación de choques de ACPI usa la base real.
- **Pilas de los hilos en ranuras al azar**: cada hilo nuevo toma una ranura libre elegida al azar entre las 1024, en vez de la
  primera libre. Sus páginas de guarda (parche 306) siguen igual.
- **Páginas de guarda en las pilas que no las tenían**:
  - la pila de arranque (la usa el hilo 0);
  - las tres pilas IST (#DF/#PF, NMI y #MC);
  - la pila principal de cada núcleo adicional (SMP).

  Debajo de cada una hay ahora una página no presente: un desbordamiento provoca un fallo en vez de pisar en silencio la memoria
  de al lado. El informe de pánico dice qué pila se desbordó.

## Lo que no cambia (dicho claro)

- El **código del núcleo** sigue cargado en la misma dirección física y en identidad (GRUB/Multiboot lo carga ahí). Moverlo
  exigiría un núcleo reubicable en la mitad alta. Queda para más adelante.
- En las pruebas del anfitrión el montón y las ranuras siguen fijos, para que los resultados se repitan.
- aarch64 no cambia.

## Comprobado

`tests/prueba_kaslr_606.py` (nueva, QEMU con dos núcleos, dos arranques):
- la base del montón cae en la ventana, alineada a 2 MiB, y es distinta en cada arranque (p. ej. `0x409e000000` y
  `0x40a0600000`);
- aparecen las 4 guardas del núcleo y arrancan los dos núcleos;
- `heap`, `ps` y un programa de Python funcionan, sin pánico.

Siguen pasando `test_heap`, `test_sched` y `test_mutex`. x86_64 y aarch64 compilan sin avisos nuevos.
