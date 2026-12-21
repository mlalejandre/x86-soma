# Parche 940: KPTI, el núcleo fuera de las tablas de los procesos (contra Meltdown)

<!-- SOMA_940_KPTI -->

Primer punto pendiente de la lista de mejoras urgentes (seguridad). Hasta aquí cada proceso tenía **una** PML4 con el núcleo
entero mapeado (PML4[0], solo para el supervisor) junto a su región (PML4[1]). En las CPU Intel anteriores a 2019, entre ellas la
del ThinkPad T480s (Core i5/i7 de 8.ª generación), un proceso puede leer memoria del supervisor que esté mapeada: la lectura
especulativa llega antes que la comprobación de permisos y deja el dato en la caché (Meltdown, CVE-2017-5754). SMEP, SMAP, NX y
ASLR no lo paran, porque el permiso sí está bien puesto: la CPU lo mira tarde.

**Permiso del autor:** este parche toca archivos protegidos (`protected.txt`). El autor dio permiso en la conversación para
`vmm.c`, `usermode.c`, `smp.c` y `switch.s`, y que KPTI arranque **encendida** con `soma.kpti=off` para quitarla. Se han
cambiado `vmm.c`, `usermode.c` y `smp.c`; `switch.s` no ha hecho falta. Ningún otro archivo protegido cambia (`vmm.h` y `pmm.h`
tampoco: lo nuevo se declara en `kpti.h`).

## Qué cambia

- **Dos PML4 por proceso** (`vmm.c`): seguidas y alineadas a 8 KiB. La del núcleo es la de siempre (la que el núcleo guarda
  como `as`); la de usuario (`as | 0x1000`) tiene en PML4[1] **la misma** PDPT del proceso (se crea al crear el espacio para que
  las dos la compartan: lo que se mapea después se ve en ambas) y en PML4[0] una **PDPT sombra** común con lo imprescindible:
  - el código de entrada y salida del núcleo (`.kpti_texto`, 1 página: los stubs de `boot.s`, `kpti_iret` y la entrada de
    `syscall`);
  - la bandera `kpti_on` (`.kpti_datos`, de solo lectura);
  - la GDT, la IDT y las TSS de cada núcleo (solo lectura), sus pilas IST y una **pila trampolín** por núcleo.
  En total 18 páginas para el núcleo 0 y unas pocas más por cada núcleo secundario; nada más del núcleo (código, datos, montón, pilas de los hilos, tablas de
  páginas) está en la vista de usuario.
- **Entrar** (`isr_common_stub`, las IPI de `smp.c`, `syscall`): lo primero es poner la PML4 del núcleo (bit 12 de CR3 a 0). Desde
  ring 3 la CPU deja el marco en el trampolín (`TSS.rsp0 = T`); el stub copia el marco a la pila de verdad del hilo, que se guarda
  en `[T]` (`kpti_pon_rsp0`: lo que antes escribía `tss_set_rsp0` en la TSS) y sigue como siempre.
- **Salir** (`kpti_iret`, la única vuelta con `iretq`; y el `sysretq`): a ring 3 copia el marco al trampolín de este núcleo (el
  `TSS.rsp0` que se lee con `str`/`sgdt`), pone la PML4 de usuario y hace `iretq`. `usermode_enter`, `smp_user_enter` y los stubs
  de las IPI saltan ahí. `SOMA_773_IRET` sigue reconociendo un `iretq` que falla (`isr_vuelta_iretq` está en `kpti_iret`).
- **NMI, #DF, #PF y #MC** (pilas IST, en las dos vistas): pueden llegar en ring 0 justo cuando el CR3 es el de usuario (las
  ventanas de entrada y salida). El stub guarda el CR3 de entrada en 8 bytes encima del marco (las TSS dejan ahora 16 libres en
  cada IST), pone el del núcleo y, si volvía a ring 0, repone el que había.
- **La PML4 del arranque** (la del núcleo) pasa a una frontera de 8 KiB (`boot.s`): con KPTI el bit 12 significa «de usuario».
- **Cuándo**: `kpti_iniciar` (en `kernel.c`, tras las protecciones de memoria y antes de los demás núcleos y del primer
  proceso). Se enciende salvo en las CPU sin el fallo: AMD, o Intel con `IA32_ARCH_CAPABILITIES.RDCL_NO`. `soma.kpti=off` en la
  línea de GRUB la quita; `soma.kpti=on` la fuerza. Antes de encenderla crea un espacio de prueba y comprueba que la vista de
  usuario comparte la región del proceso, ve el código de entrada y el trampolín y **no** ve el código, los datos, las tablas de
  páginas ni la pila del núcleo; si algo no cuadra, no la enciende y lo dice. En el arranque sale una línea `KPTI: ...`.

## Lo que cuesta

Sin PCID cada cambio de CR3 vacía la TLB (el núcleo no usa páginas globales): dos vaciados por llamada al sistema o interrupción
desde ring 3. Es el coste conocido de KPTI (Linux lo reduce con PCID; aquí queda para otro parche). En QEMU, la batería de
servicios aislados (`sbx-check` sin web, unas 2100 llamadas) tarda lo mismo con KPTI (28 s, la más lenta 2783 ms) que sin ella
(29 s, 2811 ms), pero la emulación de QEMU no tiene el coste real de vaciar la TLB; en el T480s se notará sobre todo en los procesos
que hacen muchas llamadas pequeñas. `soma.kpti=off` lo deja como antes.

## Pruebas

- `tests/test_kpti_940.c` (143 756 comprobaciones): `vmm.c` con un PMM de verdad. El par sale alineado empiece donde empiece el
  hueco de tres marcos, la vista de usuario solo tiene la sombra (sin bit de usuario) y la misma PDPT del proceso, ve lo que se
  mapea después, crear y destruir no fuga marcos (tampoco si el PMM falla en cualquier paso) y sin KPTI todo es como antes.
  Detecta los tres errores de prueba que se le metieron (no compartir la PDPT, no liberar la PML4 de usuario, no alinear).
- `tests/test_kpti_940.py` (47 comprobaciones): todo lo que corre con el CR3 de un proceso está en `.kpti_texto`; ningún
  `iretq`/`sysretq` fuera de los caminos con KPTI; los vectores IST del ensamblador son los de la IDT; desplazamientos de las
  copias; la PML4 del núcleo a 8 KiB; el orden del arranque.
- En QEMU: `sbx-check` y `sbx-check-np` (4 núcleos: núcleo propio, hilos de cálculo con páginas servidas por el núcleo 0,
  vaciado de TLB, plazos, filtros) arrancan ahora con una CPU Intel (`qemu64,vendor=GenuineIntel`) y **exigen** la línea
  `KPTI: activa`; también los escenarios SMEP/SMAP de `fault-check` y `soak-check`. `boot-smoke`, `cpu-matrix` (qemu64, Nehalem,
  max) y el resto de `fault-check` siguen con `qemu64` (AMD para QEMU): así se prueban los dos caminos. `make ci-nucleo` entero
  pasa (10 min 52 s).
- `tests/test_vmm.c` sigue igual (KPTI apagada) con un `pmm_alloc_contig` que falla si se llama.

## Pendiente

- **PCID** (que la TLB no se vacíe en cada entrada y salida).
- Verlo en el T480s: la línea `KPTI: activa` en el arranque y que todo siga igual.
