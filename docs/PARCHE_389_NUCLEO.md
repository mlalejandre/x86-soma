# Parche 389 · Núcleo: NMI y #MC con pila propia, y la salida de las llamadas al sistema sin interrupciones

**Hace falta `make`** (cambian `src/arch/x86_64/idt.c`, `smp.c` y `usermode.c`). Requiere el 388. Solo x86_64.

```
python3 parche_389_nucleo.py
python3 parche_389_nucleo.py --comprobar
```

Para quitarlo: `python3 parche_389_nucleo.py --revertir`.

## El problema

Punto 9 de la auditoría. Hay dos momentos en los que el núcleo corre en ring 0 con **la pila que eligió el programa de usuario**:

* las tres primeras instrucciones de `usermode_syscall_entry`, antes de cambiar a la pila del núcleo;
* las dos últimas, entre `popq %rsp` y `sysretq`.

Si en ese momento llega una interrupción, la CPU no cambia de pila (ya está en ring 0) y apila el marco de la interrupción en esa
dirección. Un programa de usuario (por ejemplo, uno compilado con `cc` dentro de SOMA) pone en RSP una dirección del núcleo antes
de `syscall` y el núcleo escribe en ella.

* **Las IRQ normales** están cerradas al entrar (SFMASK quita IF). Al salir dependía de que cada llamada al sistema volviera con
  IF=0. Hoy todas lo hacen, pero bastaba una sola ventana de espera olvidada (solo `usermode.c` abre 22, y
  cada llamada del navegador, la voz o la IA llama a más código del núcleo).
* **La NMI y la #MC** no se pueden cerrar. Usaban la pila actual.

## Qué cambia

* `usermode.c`: `cli` justo después de `call usermode_syscall`. Ya no depende de cada llamada (`sysretq` repone las banderas
  del usuario desde R11, así que el programa sigue con sus interrupciones).
* `idt.c`: la NMI (vector 2) usa IST2 y la #MC (vector 18) IST3, con 16 KiB cada una, como IST1 de #DF/#PF. Es lo que hace Linux.
* `smp.c`: cada núcleo secundario recibe también sus pilas IST2 e IST3. La IDT es común, y sin ellas una NMI en un secundario
  saltaría a la pila 0.

## Pruebas

* `make ci`, `make ARCH=x86_64 WERROR=1` (gcc 13 y 14), `boot-smoke`, `cpu-matrix` (varios procesadores y núcleos), `sbx-check`
  (procesos de ring 3, que entran y salen por `syscall`/`sysretq` sin parar) y `fault-check`.
* En QEMU con 4 núcleos, una NMI desde el monitor (`nmi`) da el informe de pánico normal de «Non-maskable Interrupt» en lugar de
  un triple fallo.
* `--comprobar` mira que las tres piezas están y que la NMI y la #MC apuntan a IST2 e IST3 (no necesita el compilador del núcleo).
