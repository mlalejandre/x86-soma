# Parche 434 · Rueda de los ratones USB y apagado en sobremesa

**Hace falta `make`.** Requiere el 362.

## 1. La rueda del ratón USB

### El fallo

Con un ratón USB, la rueda no hacía nada (con el del trackpad o PS/2 sí). SOMA ponía todos los ratones USB en el protocolo
**boot** (`SET_PROTOCOL(0)`), que solo garantiza botones, X e Y; muchos ratones no mandan la rueda en ese protocolo, o mandan
un cuarto byte a 0. Además solo se leían los 8 primeros bytes del informe.

### Ahora (`src/core/hid_proto.c`, `src/arch/x86_64/xhci.c`)

* Al conectar el ratón se pide su **descriptor de informe** (`GET_DESCRIPTOR` 0x22) y se analiza: páginas, usos, tamaños,
  cuentas, Report ID, `Push`/`Pop`, elementos constantes de relleno. De ahí sale en qué bit empiezan y cuánto ocupan los botones,
  X, Y y la rueda.
* Si se entiende, el ratón pasa a protocolo **report** (`SET_PROTOCOL(1)`) y cada informe se lee con ese mapa: vale para los
  ratones con Report ID (los receptores que son a la vez teclado y ratón), con 16 botones y con ejes de 12 o 16 bits.
* Si no se entiende, todo sigue como antes (boot).
* Se lee el informe entero (hasta 64 bytes, antes 8). `struct hid_mouse` lleva ahora X e Y de 16 bits.
* La consola dice cuál usa, una vez: `USB: raton en protocolo report (con rueda)`.

Es el mismo controlador en x86_64 y en la Raspberry Pi 5.

## 2. El apagado en sobremesa

### El fallo

En algunos sobremesa, «Apagar» dejaba el equipo encendido («Firmware no ha apagado: equipo detenido») o se volvía a encender
al momento. Dos causas:

1. **Sin intérprete, sin apagado.** El apagado dependía del intérprete de ACPI (uACPI). Si no arrancaba con la DSDT de esa placa
   (o en modo seguro, o con `soma.acpi=off`), o su S5 volvía sin apagar, solo se probaban los puertos de apagado de QEMU y
   VirtualBox, que en un PC no hacen nada.
2. **Algo lo volvía a encender.** Un ratón o teclado USB con el «despertar» armado, o la tarjeta de red con PME (Wake-on-LAN)
   activado por la BIOS, encendían el equipo nada más apagarlo.

### Ahora

* **S5 a mano** (`src/core/acpi_s5.c` y `acpi_s5_directo` en `acpi_sys.c`), si el intérprete no está o no ha apagado:
  1. busca la FADT (RSDT o XSDT) y el paquete `\_S5` en la DSDT o en las SSDT (Byte/Word/DWord, `Zero`, `One`, con `\` delante);
  2. si la placa no está en modo ACPI (SCI_EN a 0), escribe ACPI_ENABLE en SMI_CMD y espera hasta 3 s;
  3. limpia WAK_STS en PM1a_EVT/PM1b_EVT;
  4. escribe SLP_TYP y después SLP_EN en PM1a_CNT y PM1b_CNT (los de 64 bits si están; en E/S o en memoria) o, en placas
     *hardware-reduced*, en el SLEEP_CONTROL_REG;
  5. si no hay `\_S5`, prueba SLP_TYP 7 (Intel) y 5 (AMD).
* **Antes de apagar**: el controlador USB se para y sus puertos quedan sin despertar (WCE/WDE/WOE a 0) (`xhci_apagar`), y se
  desactiva el PME de todos los dispositivos PCI con gestión de energía (`acpi_s5_prepara`). Wake-on-LAN deja de funcionar, pero
  SOMA no lo usa.
* `acpi` enseña ahora con qué se apagaría: dónde está `\_S5` y sus valores, PM1a/PM1b, SMI_CMD, si la placa es hardware-reduced
  y si está en modo ACPI. Si un equipo sigue sin apagarse, esa línea y la salida de `poweroff` por la consola serie dicen por qué.

## Prueba

* `tests/test_apagado_434.c` (en `make ci`, con ASan y UBSan), 27 comprobaciones: FADT de ACPI 1.0 y 6 (registros de 32 y 64
  bits, E/S y memoria, hardware-reduced), `\_S5` en sus formas (Intel 7, AMD 5, `One`/`Zero`, PkgLength de 2 bytes, cortado, sin
  NameOp), los valores de PM1_CNT; tres descriptores de ratón reales (el clásico con rueda; uno con Report ID, 16 botones y ejes
  de 12 bits; un receptor teclado+ratón con ejes de 16 bits), sin rueda, sin X/Y, informes de otro Report ID o cortos; y 30 000
  entradas hostiles.
* En QEMU con un ratón USB (`-device qemu-xhci -device usb-mouse`): sale `USB: raton en protocolo report (con rueda)`, el puntero
  se mueve y la rueda desplaza una página del Navegador.
* En QEMU, con el intérprete apagado a propósito (solo en la prueba), `poweroff` apaga la máquina por el camino a mano; con el
  intérprete, igual que antes. `acpi` dice `\_S5 en la DSDT (SLP_TYP 0/0) | PM1a 0x604 E/S | SMI_CMD 0xB2 ACPI_ENABLE 0xF1`.

No tengo tu sobremesa para probarlo en hardware real. Si sigue sin apagarse, mándame la línea `Apagado S5:` de la orden `acpi` y
lo que sale por la consola serie al apagar.
