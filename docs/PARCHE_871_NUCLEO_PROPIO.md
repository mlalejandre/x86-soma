# Parche 871 — El navegador en su propio núcleo

<!-- SOMA_871_NUCLEO_PROPIO -->

Hasta ahora, todo el código de ring 3 que no era un hilo de cálculo corría en el núcleo 0: el hilo principal del navegador
aislado (JavaScript, maquetación, pintado), y también el del reproductor, Python, los emuladores y la IA. El núcleo 0 es también
el que pinta el escritorio, atiende el teclado y el ratón y ejecuta el planificador. Mientras una página pesada trabajaba, el
navegador y el escritorio se turnaban un solo núcleo, aunque el ThinkPad tuviera otros tres casi parados.

Este parche es la «fase 3» del análisis del 862, empezando por el navegador: **su hilo principal corre en un núcleo secundario
entero para él**, y el núcleo 0 queda para el escritorio.

## Cómo funciona

- **En el secundario** (`smp.c`, `smp_np_*`): el proceso es un hilo de usuario más (el `ujob` de los hilos de cálculo, con
  `np = 1`), pero sin final propio: termina cuando termina el proceso. `np` y el aviso quedan puestos antes de publicar el trabajo al secundario
  (`user_start_ex`). Al principio se ponían justo después, y la primera llamada al sistema de un proceso rápido podía llegar
  antes: su #UD se tomaba por un fallo y el proceso moría. Lo encontró la prueba de la IA del 873, una vez de cada cuatro.
- **Sus llamadas al sistema**: en los secundarios la instrucción `syscall` no está activa (EFER.SCE a 0) y da #UD.
  `smp_np_syscall` (desde `idt.c`) mira si en `rip` hay un `syscall` (0F 05). Si lo hay, deja el número y los tres argumentos en
  el `ujob`, avisa al núcleo 0 con la IPI del 870 (vector 67) y espera la respuesta durmiendo: MWAIT sobre el buzón o, sin MWAIT,
  HLT, y el núcleo 0 le manda un IPI al contestar. Con la respuesta, avanza `rip` 2 bytes y vuelve a ring 3. Dos llamadas se
  contestan allí mismo, porque no necesitan al núcleo 0: la hora (`SYS_UPTIME_MS`) y ceder (`SYS_YIELD`; el núcleo es suyo).
  Cualquier otra excepción termina el hilo, como a los hilos de cálculo.
- **En el núcleo 0, un intermediario** (`usermode.c`, `np_bucle`): el hilo del núcleo que siempre ha representado al proceso
  (con su CR3 y su `usermode_cur`) no entra en ring 3 (`usermode_enter_np` deja el mismo marco que `usermode_enter`). En su lugar:
  - ejecuta cada llamada pedida con `usermode_syscall`, exactamente como si viniera de ring 3 en el núcleo 0;
  - sirve las páginas nuevas que pide el proceso (867; `servir_hilos` atiende ahora también a los procesos con núcleo propio);
  - vigila su plazo y su parada (`usermode_stop`).

  El proceso termina como siempre, con `usermode_leave`, y al terminar el hilo `smp_user_kill_owner` para el núcleo propio. Si
  el proceso falla en el secundario, el intermediario lo termina con ese fallo y el mismo informe (`usermode_on_fault`). Tras
  atender algo, el intermediario sigue mirando 3 ms cediendo la CPU en cada vuelta (el escritorio va antes), y después se duerme
  hasta el siguiente aviso.
- **Páginas nuevas por adelantado** (`servir_hilos`): al servir una página pedida desde otro núcleo, el núcleo 0 prepara también
  las 15 siguientes de la misma región, porque los montones crecen hacia adelante. Lo hace **antes** de contestar: en la reserva
  alta el marco se pone a cero después de entrar en las tablas, y el hilo no debe poder verlo a medias. **La prueba encontró esa
  carrera**: con la respuesta antes, el navegador cayó una vez leyendo basura.
- **Cuándo**: solo si sobran núcleos. Tiene que haber 4 o más en marcha y, aparte, al menos 2 núcleos físicos libres
  (`smp_np_elegible`); si no, como antes. En el T480s (4 núcleos, 8 hilos) el navegador se lleva un núcleo físico, y
  `smp_parallel` no usa ni ese núcleo ni su hermano de hyperthreading. Lo pide el navegador (`uexec_spec.nucleo_propio`, en
  `web_r3.c`). Se apaga con la opción de arranque `soma.nucleo_propio=no`.
- **`cpus`** dice cuántos procesos tienen núcleo propio, y cuenta las peticiones de páginas, no las páginas: cada una trae hasta
  16. La prueba de `sbx test` del 867 pide ahora al menos 1024/16 peticiones por hilo, en lugar de 1024. Con el contenido de la
  memoria comprobado igual: 1 hilo, 65 peticiones para sus 4 MiB y su pila.

## Qué no cambia

El protocolo entre el núcleo y el navegador (la cola de órdenes, el estado, la superficie) ya aguantaba que el proceso se
interrumpiera en cualquier instrucción, y ahora corre a la vez de verdad. El núcleo no quita páginas al navegador mientras vive (el
único que recorta regiones es el de los servicios de una llamada, `svc_trim`). Por eso, de momento, solo el navegador pide núcleo
propio. Los demás procesos (el reproductor, Python, los emuladores, la IA) son los siguientes candidatos, uno a uno y con sus
pruebas.

**Queda un caso teórico** (desde el 867): si dos hilos de cálculo de un mismo proceso tocan la misma página nueva de la reserva
alta justo mientras el núcleo 0 la pone a cero, el segundo podría ver el contenido anterior del marco durante un instante. Antes
del 867, los dos hilos morían.

## Pruebas

- `tests/prueba_nucleo_propio_871.py` (QEMU con 4 núcleos y el banco web: `sh tools/banco_web/prepara.sh`):
  - el navegador corre en un núcleo propio y `cpus` lo cuenta;
  - las 5 cargas salen bien: la prueba de JavaScript tres veces, que informa las tres, y `bootstrap.html` y `largo.html`;
  - nada cae y el sistema responde.
- Las pruebas de QEMU del navegador, pasadas también con 4 núcleos (normalmente usan 2, donde el núcleo propio no se activa):
  - la portada de 120 fotos (`prueba_navegador_341`, con 4 GiB y 512 MB);
  - las descargas (`prueba_descargas_733`: 10 de 10; `prueba_descargas_825`: 5 de 5);
  - subir un formulario (`prueba_subir_823`);
  - las contraseñas (`prueba_claves_824`: 6 de 6);
  - el vídeo en la página (`prueba_video_832`: 5 de 5).
- `make test`, `make ci-nucleo` (con 2 núcleos, el camino de siempre) y `github_check.py`.

En QEMU no se puede medir la ganancia: sin aceleración y con dos núcleos reales en esta máquina para cuatro virtuales. La
prueba de JavaScript da lo mismo con y sin núcleo propio (la primera carga, algo más lenta por las páginas nuevas). En el ThinkPad,
con una página pesada abierta, el escritorio (`escritorio latencia`, `cpus`) no debe notar al navegador, y el navegador no debe
notar al escritorio.
