# Parche 575 — La red, ACPI y los servicios aislados avisan en vez de sondear

<!-- SOMA_575_AVISOS -->

Fase 2 (reposo por eventos), lo que quedaba tras el 569: con el escritorio vacío seguían unos 90 despertares por segundo, casi todos
de hilos que miraban periódicamente si tenían trabajo: `netd` (10-40), `acpisci` (10) y `svc` (10), además del escritorio (20).

## El cambio

**Tarjeta de red por interrupción (MSI).**
- `pci_msi_pon` (`pci.c`): programa MSI o MSI-X hacia el LAPIC del procesador de arranque con el vector 65. No necesita el IOAPIC ni
  las tablas de enrutado de ACPI. Solo con el modo APIC activo.
- virtio-net (QEMU): MSI-X solo para la cola de recepción (con MSI-X la cabecera heredada tiene dos registros más; la MAC ya se leyó).
- Intel e1000e (el Ethernet del T480s y el 82574 de QEMU): MSI (no MSI-X, que reparte las causas con IVAR), avisos de recepción y
  de cambio de enlace; la interrupción lee ICR (si no, no vuelve a avisar), y tras un reinicio de la tarjeta se vuelven a pedir.
- `netif` (genérico): campo `irq_on` en `netif_ops`, `netif_irq_prepara` (se prueba una vez por interfaz), `netif_irq` (la llama
  el vector 65). `netd` lo pide en cuanto el modo APIC está activo; con aviso, en reposo mira una vez por segundo y la interrupción lo
  despierta al momento. WiFi y red por USB, como antes.

**SCI de ACPI por el IOAPIC.** `apic_sci_ruta` (`apic.c`) enruta la IRQ del SCI (la de la FADT, 9 en QEMU y en el T480s) al
vector 66, por nivel y con la polaridad de la MADT (activa baja si no dice nada). La interrupción enmascara la línea y despierta
al hilo `acpisci`, que llama al manejador de uACPI (borra la causa), atiende lo de siempre y la vuelve a abrir. Sin evento, mira
cada segundo (antes, cada 100 ms).

**Servicio aislado sin sondeo.** El proceso de ring 3 de los servicios (`svc`) miraba cada 100 ms si había petición, por si se
perdía el aviso. Ahora duerme con `thread_sleep_aviso` sobre un indicador que `svc_call` y `svc_kill` ponen antes de despertarlo
(el aviso no se pierde) y mira cada 2 s por si acaso.

Sin modo APIC (`soma.apic=off`, o equipos sin IOAPIC) no se pide nada de esto y todo sigue como antes.

## Medido (QEMU, escritorio vacío)

| | 574 | 575 |
|---|---|---|
| Despertares por segundo | ~90 | ~30 |
| `netd` / `acpisci` / `svc` | 40 / 10 / 10 | 1 / 1 / 0 |

- Servidor web tras 40 s sin tráfico: 1-5 ms con virtio-net y con e1000e (antes, hasta 100 ms).
- Botón de encendido de QEMU (`system_powerdown`): SOMA se apaga a los 0,5 s, por el SCI.
- Partitura por la IA con `-smp 2`: bien.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/arch/x86_64/pci.c`, `pci.h` | `pci_msi_pon` |
| `src/net/netif.c`, `netif.h` | `irq_on`, `netif_irq_prepara`, `netif_irq`, `netif_irq_activa` |
| `src/drivers/virtio_net.c`, `src/drivers/e1000e.c` | sus `irq_on` |
| `src/arch/x86_64/iwl.c`, `xhci.c`, `src/arch/aarch64/wifi.c` | `irq_on` = 0 |
| `src/arch/x86_64/boot.s`, `idt.c` | vectores 65 y 66 |
| `src/arch/x86_64/apic.c`, `apic.h` | `apic_sci_ruta`, `apic_sci_mascara` |
| `src/arch/x86_64/acpi_sys.c` | el hilo del SCI con aviso |
| `src/arch/x86_64/sandbox.c` | el servicio duerme hasta que le avisan |
| `src/core/thread.c`, `tests/stubs_sched.c` | `netd` |
| `CHANGELOG.md`, `docs/RENDIMIENTO.md`, `docs/INDICE.md` | |

## Comprobado

- `make WERROR=1` en x86_64 y aarch64; `boot-smoke`, `cpu-matrix`, `idle-check`, `soak-check`, `sbx-check`; `test_sched` y
  `test_mutex`. `make ci`.
- Necesita `make`. En el T480s conviene comprobar las teclas Fn (llegan por el EC y el SCI) y el cable de red.
