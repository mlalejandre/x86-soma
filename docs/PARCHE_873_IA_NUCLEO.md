# Parche 873 — La IA, la voz y JavaScript en su propio núcleo

<!-- SOMA_873_IA_NUCLEO -->

Tras el navegador (871) y el vídeo (872), los otros programas de ring 3 que calculan mucho:

- **la IA local** (`ia_sys.c`, llama.cpp). Su hilo principal también calcula: es el que marca el paso en cada barrera de ggml, y
  al generar texto se turnaba el núcleo 0 con el escritorio;
- **el reconocimiento de voz** (whisper.cpp) y **el intérprete de JavaScript** (`js`), los dos lanzados por
  `usermode_exec_region`.

Los tres piden núcleo propio, con las mismas condiciones que el 871: 4 núcleos o más en marcha y 2 núcleos físicos libres aparte.
Sus hilos de cálculo van a los núcleos que quedan; el hilo principal ya no se los quita al núcleo 0.

## La base de FS

La IA y la voz fijan la base de FS (su almacenamiento por hilo) con `SYS_SOMA_FS`. Con núcleo propio, la llamada va al núcleo 0
como las demás: allí se valida y se anota en el proceso (`fs_base`, que heredan sus hilos de cálculo). Pero el registro que
cuenta es el del núcleo donde corre el proceso, así que `smp_np_syscall` escribe la base en el secundario cuando la respuesta es
buena (y en el `ujob`).

## Un fallo del 871 que encontró esta prueba

`smp_np_start` publicaba el trabajo al secundario y después lo marcaba como núcleo propio. La IA es rápida, y su primera llamada
al sistema podía llegar antes de la marca: el #UD se tomaba por un fallo y el motor moría («el proceso del motor murió por un
fallo», una vez de cada cuatro). Se corrige en el 871 (`user_start_ex`: la marca va antes de publicar el trabajo).

## Pruebas

- `tests/prueba_ia_329.py` (QEMU con 4 núcleos y `-cpu max`, modelos diminutos): la IA corre en un núcleo propio y la prueba lo
  dice («núcleo propio: 1»). Los números coinciden con los de llama.cpp en el anfitrión: tokenizadores, embedding, generación
  voraz, el modelo roto que lanza una excepción y la memoria. 14 de 14, seis veces seguidas con el arreglo del 871.
- `tests/prueba_progz_314.py` con 4 núcleos (`js` con núcleo propio, `python` y `cc`): 6 de 6.
- `make test`, `make ci-nucleo` y `github_check.py`.
