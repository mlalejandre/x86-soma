# Parche 867 — Los hilos de cálculo pueden usar memoria nueva

<!-- SOMA_867_HILOS_MEMORIA -->

Los hilos de cálculo de un proceso (llamada 32, `SYS_SOMA_THR`: la voz, la IA, los emuladores y el reproductor de vídeo) corren
en ring 3 en los núcleos secundarios. Hasta ahora, si uno tocaba una página de su memoria bajo demanda que aún no tenía marco
(PARCHE 138), **moría** con un fallo de página. El secundario no puede reservar el marco: el PMM y las tablas de páginas de los
procesos solo los toca el núcleo 0. Por eso cada programa con hilos tenía que tocar antes toda la memoria que fueran a usar sus
hilos (pilas, montón, buffers del decodificador). Con esa regla, repartir más trabajo entre núcleos (el navegador, los servicios
aislados) era frágil: un búfer sin tocar y el proceso caía.

Este parche es la base de lo que viene: deja que el trabajo de los hilos toque memoria nueva, como el hilo principal.

## Cómo funciona

- **En el secundario** (`smp_user_pf`, `smp.c`; se llama desde el manejador de excepciones de `idt.c` antes que
  `smp_user_fault`): un fallo de página de un hilo de cálculo **con la página ausente** (bit 0 del código de error a 0) no lo
  termina. Deja la dirección en su `ujob`, cuenta un pedido y espera dando vueltas con `pause` (con IF=0, dentro del manejador).
  Cuando el núcleo 0 lo sirve, hace `invlpg` y vuelve a ejecutar la instrucción. Si lo deniega, el hilo termina con el fallo, como
  antes (−1014). Un fallo con la página presente (permisos: escribir en la entrada, ejecutar en el montón) ni se pide.
- **En el núcleo 0** (`servir_hilos`, `usermode.c`): mira si hay pedidos de los hilos del proceso actual y los resuelve con la
  misma función que usa para su hilo principal (`demand_map`, sacada de `usermode_demand_fault` sin cambiar lo que hace). Hay
  tres sitios donde CR3 es el del proceso y el núcleo no tiene nada a medias:
  - al entrar en cada llamada al sistema del proceso (incluida la espera de un hilo con op 3);
  - en cada vuelta de la espera de op 2;
  - en el tic del reloj que interrumpe al proceso en ring 3. Así no se queda colgado un hilo principal que espera a sus hilos
    dando vueltas sin llamar al sistema, como las barreras de ggml.
- **Denegado**: fuera de sus regiones bajo demanda, o sin memoria (la reserva del sistema). En ese caso solo cae ese hilo y el
  proceso lo ve en op 2/3 (antes moría igual).
- **Dos hilos en la misma página**: el segundo pedido encuentra el marco ya puesto y se da por servido.
- **El proceso termina mientras un hilo espera**: `smp_user_kill_owner` no puede avisar con una interrupción (IF=0 en el
  manejador), así que marca `parar` y el hilo sale solo. El pedido se retira con compare-and-swap, por si el núcleo 0 lo está
  contestando en ese momento.
- **Las tablas de páginas**: solo las cambia el núcleo 0 y solo para añadir entradas, y la TLB no guarda las ausentes. No hace
  falta avisar a los demás núcleos; el `invlpg` del secundario es por prudencia.
- **`cpus`** dice cuántas páginas nuevas se han servido a hilos de cálculo.

**Tocar la memoria de antemano sigue siendo lo más rápido**: un fallo servido así espera a que el núcleo 0 pase por uno de esos
sitios, lo que puede ser hasta 1 ms con el proceso calculando. Por eso el reproductor sigue tocando sus pilas y su montón (864,
865). Lo que cambia es que una página olvidada ya no tumba el proceso.

## Pruebas

- **`sbx test`** (`tools/sbx_check.py`, en `make ci-nucleo` y en GitHub), con dos operaciones nuevas del servicio hostil
  (`sbxevil`):
  - `SBX_EVIL_HILOS_MEM`: hasta 3 hilos llenan 4 MiB nuevos cada uno, con la pila también en memoria sin tocar. Se comprueba el
    contenido y que el núcleo 0 sirvió al menos 1024 páginas por hilo. En QEMU con 4 núcleos: 3 hilos, 3075 páginas.
  - `SBX_EVIL_HILO_FUERA`: un hilo escribe tras el final de su montón. Cae con #PF (−1014) y no se queda esperando.
  - Además, la memoria vuelve al terminar.
- **`sbx_check.py`** arranca ahora QEMU con 2 núcleos (`--smp`, 2 por defecto). Con uno solo, la prueba nueva se omitiría. El resto
  de `sbx test` sigue igual con 2.
- El resto de `make ci-nucleo`, `make test` y las pruebas de vídeo con hilos (864, 865, 866).
