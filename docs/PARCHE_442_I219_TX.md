# Parche 442: la transmisión de las I219 arranca como en Linux

Con el 441, el Dell OptiPlex 5090 ya reconocía su Ethernet (I219-LM 8086:15F9) y había enlace a 1000 Mbit/s, pero `red` decía
«enviadas 32 (errores 512), recibidas 364»: se recibía de todo y no salía nada. Las 32 primeras tramas llenaban el anillo de
transmisión, la tarjeta no las cogía nunca y el router no llegaba a ver la petición de DHCP.

## Qué faltaba (comparado con Linux, `ich8lan.c` y `netdev.c`)

| Qué | Dónde en Linux | Antes | Ahora |
|---|---|---|---|
| Bit 22 de TXDCTL(0) y TXDCTL(1) («debe ser 1») | `e1000_initialize_hw_bits_ich8lan` | no | sí |
| Bit 22 y PHYPDEN de CTRL_EXT | igual | no | sí |
| TARC0 bits 23, 24, 26, 27; TARC1 24, 26, 30 y el 28 según MULR | igual | no | sí |
| RFCTL sin el filtro NFS; ECC del buffer de paquetes; MEHE | igual | no | sí |
| TXDCTL: escribir cada descriptor al terminarlo (WTHRESH 1) y prefetch 31 | `e1000_init_hw_ich8lan` | no | sí |
| TARC0 con **2** peticiones pendientes (errata de SPT/KBL) | `e1000_configure_tx` | **3** (al revés) | 2 |
| DRV_LOAD: el driver manda (el firmware de gestión, ME/AMT, se aparta) | `e1000e_get_hw_control` | no | sí |
| Vaciar los anillos si el firmware dejó la DMA a medias (`PCICFG_DESC_RING_STATUS`, bit 8) | `e1000_flush_desc_rings` | no | sí |

Lo de la tarjeta clásica (82574L y 82540EM de QEMU) no cambia, salvo que la memoria de los anillos se reserva antes del
reinicio.

## Si aún no sale nada

`red` enseña una línea más: `TX: TDH … TDT … TCTL … TXDCTL … TARC0 … CTRL_EXT … | anillos bien/vaciados`. Si TDH se queda en 0
mientras TDT avanza, la tarjeta no está cogiendo los descriptores; la primera vez que pasa, `dmesg e1000e` lo apunta con esos
registros. Con el informe (Ajustes > Sistema > Guardar informe) se puede seguir.

## Pruebas

- `tests/test_e1000e_442.c`: el driver con un bus PCI de mentira y el MMIO en memoria: tras arrancar la 15F9 están todos los bits
  de la tabla, TARC0 con 2 peticiones aunque el arranque anterior dejara 3, los anillos se vacían si el hardware lo pide (primero
  la transmisión y, si sigue, la recepción), y una transmisión que no avanza se cuenta y se dice una vez.
- En QEMU, las tarjetas e1000 (82540EM) y e1000e (82574L) siguen pidiendo y recibiendo su dirección por DHCP.
