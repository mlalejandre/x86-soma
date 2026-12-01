# Parche 443: la I219 que recibe y no envía (lo que faltaba de Linux y dos rescates)

Con el 442, el Dell OptiPlex 5090 (I219-LM 8086:15F9, chipset Q570) seguía igual: enlace a 1000 Mbit/s, 60 tramas recibidas y
ninguna enviada. El informe decía `TDH 0 TDT 0 TCTL 0003F0FA TXDCTL 0141001F TARC0 2D800403`: la tarjeta no había cogido ni el
primer descriptor (TDT 0 porque las 32 tramas dieron la vuelta al anillo).

## Qué cambia

| Qué | Dónde en Linux | Antes | Ahora |
|---|---|---|---|
| TCTL sobre el valor de fábrica: se conservan MULR, RRTHRESH y los bits reservados; con RTLC | `e1000e_configure_tx` | se escribía entero (todo eso a 0) | se conserva |
| Reinicio con TCTL = PSP y, tras él, KABGTXD.BGSQLBIAS; se borra PHYRA | `e1000_reset_hw_ich8lan`, `get_cfg_done` | no | sí |
| GCR con *snoop* en todo (la tarjeta lee pasando por la caché) | `e1000e_set_pcie_no_snoop` | lo que dejara el firmware | como Linux |
| PBA: 26 KiB para recibir, el resto para enviar | `e1000e_reset` | el de fábrica | 26 |
| TXDCTL(1) igual que TXDCTL(0) | `e1000_init_hw_ich8lan` | solo la 0 | las dos |
| Latencia pedida a la plataforma (LTR) al subir y bajar el enlace | `e1000_platform_pm_pch_lpt` | nunca | sí |
| Descriptores y tramas llevados a memoria (`clflush`) antes de avisar a la tarjeta | — | no | sí |
| Un hueco siempre libre en el anillo (TDT nunca alcanza a TDH: anillo «vacío») | `E1000_DESC_UNUSED` | se llenaba entero | 31 de 32 |

## Si aun así no avanza: dos rescates

El driver mira el descriptor más antiguo en vuelo. Si lleva más de 200 ms sin salir **con el enlace arriba** (sin enlace la
tarjeta puede guardarlos), lo dice en `dmesg` con los registros y:

1. **Rescate 1**: apaga la transmisión, monta el anillo de nuevo, las colas y el arbitraje, y la enciende.
2. **Rescate 2** (si el 1 no basta): reinicio completo del MAC **y del PHY a la vez** (`CTRL.PHY_RST`, si el firmware lo
   permite: FWSM.RSPCIPHY), como hace Linux: «así se reinicia el interfaz entre el MAC y el PHY». El enlace se negocia otra
   vez (unos segundos) y todo se programa de nuevo.

Después de los dos, solo se cuenta (sin bucles). `red` dice cuántos rescates hubo y si funcionaron, y enseña una línea `TX2`
con GCR, PBA, LTR, la cola interna (FIFO) y los valores de fábrica de TCTL, TXDCTL, TARC0, GCR y PBA. Con eso, en el informe,
se ve qué parte faltaba.

## ACPI del Dell: el DSDT no cargaba

El informe también decía `failed to load 'DSDT' … CNVW.CWAR: failed to map memory`: en este Dell el MMIO de 64 bits del PCI
empieza en 256 GiB (allí está la pantalla del firmware), y `uacpi_kernel_map` rechazaba toda la ventana 256–512 GiB porque el
montón del núcleo vive en 256 GiB. Ahora solo se rechaza lo que de verdad ocupa el montón (con 1 GiB de margen); una dirección
imposible (más allá de lo que direcciona la CPU, como el BAR de un dispositivo ausente) se lee como hardware ausente (todo a
FF), y lo que no se pueda proyectar se apunta en `dmesg` con su dirección.

## Pruebas

- `tests/test_e1000e_443.c`: tras arrancar la 15F9, GCR, PBA, KABGTXD, TXDCTL(1), TCTL con RTLC y lo de fábrica, PHYRA; la LTR a
  1000 Mbit/s (185 × 1024 ns) y sin enlace; 31 tramas en vuelo como mucho; las enviadas se liberan; un atasco pasa por el
  rescate 1, luego el 2 (recepción y transmisión de nuevo, sin PHY_RST puesto) y luego solo se cuenta; sin enlace no hay
  rescate, y al volver el enlace se cuentan los 200 ms desde entonces.
- `tests/test_e1000e_442.c`: ajustada al hueco libre (31 tramas llenan el anillo).
- `tests/test_acpi_mapa_443.c`: qué regiones del AML se proyectan (el MMIO a 384 GiB sí, el montón no, una dirección imposible
  como hardware ausente).
- En QEMU, e1000 y e1000e siguen pidiendo y recibiendo su dirección por DHCP.
