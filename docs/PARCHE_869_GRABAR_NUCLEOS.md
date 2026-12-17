# Parche 869 — Grabar la pantalla y exportar vídeo en varios núcleos

<!-- SOMA_869_GRABAR_NUCLEOS -->

El codificador H.264 de SOMA (`src/core/h264_enc.c`, PARCHE 616) lo usan la grabación de pantalla (en el núcleo, `scrcap.c`) y la
exportación del montaje (en el reproductor aislado, `vp_cod.c`, PARCHE 631). Codificaba cada trama entera en un solo núcleo. En
la grabación era además el núcleo 0, el que pinta el escritorio, así que grabar la pantalla a 1080p le quitaba la mitad del tiempo
de cada trama.

## Qué cambia

- **La trama en cortes (slices)** (`h264e_cortes`): franjas de filas de macrobloques, cada una con su cabecera y su propio
  `mb_skip_run`, que se codifican a la vez y se escriben en orden. Para que un corte no dependa de otro, lo de otro corte cuenta
  como «no disponible», que es lo que dice la norma: ni para la predicción intra ni para el contexto nC de CAVLC (`f0`, la primera
  fila del corte, en `nc_luma`, `nc_croma` y `mb_intra`). Lo demás ya era independiente, porque cada macrobloque solo toca lo suyo
  (su sitio en la reconstrucción, en la trama anterior y en `tc`) y el movimiento es siempre cero. El codificador sigue siendo
  puro: quien lo usa dice cuántos cortes quiere y da la función que los reparte. `fn(idx, n, arg)` hace los cortes `idx`,
  `idx + n`, …, así que sirve con cualquier número de núcleos, también uno. Con 8 cortes, el flujo crece un 0,2 %.
- **Grabación de pantalla** (`scrcap.c`): 8 cortes repartidos con `smp_parallel`, uno en cada núcleo libre (con la IA o una
  consola en marcha, menos; con `cpus 1`, todos en el 0).
- **Exportación del montaje** (`vp_cod.c`, ring 3): 8 cortes repartidos en el hilo principal y hasta 3 hilos de cálculo
  (`ithread_create` de `vp_libc.c`, los del 864). Si en ese momento no hay núcleo libre para un hilo, su parte la hace el
  principal: cada corte es independiente y no hay que esperar a nadie.

## Cuánto se gana

En QEMU con 2 núcleos (sin aceleración; en el ThinkPad, con 4 núcleos, debería ser más):

| | Antes (868) | Con el 869 |
|---|---|---|
| Grabar la pantalla a 1080p: ms de codificación por trama | 14–15 | 6 |
| Exportar un montaje a 1080p (212 fotogramas): codificación en ring 3 | 38,7 s | 16,5 s |
| … el núcleo esperando al codificador | 18,9 s | 3,2 s |
| … la exportación entera | 51,8 s | 45,9 s |

La exportación ahora la limita componer los fotogramas, que se hace en el núcleo.

## Pruebas

- **`tests/test_h264_616.py`** (en `make test`) también con 3, 4 y 8 cortes. El banco los reparte en 3 trozos y los ejecuta al
  revés (si un corte dependiera de otro, se vería), y lo que decodifica ffmpeg tiene que ser **exactamente** la referencia del
  codificador: 176×144, 640×360, 1080p y 208×120.
- **`tests/prueba_grabacion_616.py`** (QEMU, grabar a 1080p en el pendrive): todo bien, con 6 ms por trama.
- **`tests/prueba_montaje_631.py`** (QEMU, exportar a 1080p con el codificador en ring 3): 11 de 11.
- `make test`, `make ci-nucleo` y `github_check.py`.
