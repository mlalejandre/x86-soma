# Parche 492 · Elegir al arrancar: escritorio, terminal o a prueba de fallos

Petición del propietario: «poder elegir al inicio mediante GRUB un arranque en la terminal de SOMA o con el escritorio nuevo
(limpieza y claridad), además de un modo a prueba de fallos».

## El menú

Al encender sale el menú de GRUB con tres entradas, en este orden; sin tocar nada arranca la primera:

| Entrada | Qué hace |
|---|---|
| **SOMA - Escritorio** | Lo de siempre: el escritorio con la barra y el panel de SOMA. |
| **SOMA - Terminal (modo texto)** | La terminal de SOMA a pantalla completa, sin escritorio. Espera a que el arranque termine (sus mensajes no se mezclan), deja la pantalla limpia y dice dos cosas: `help` (las órdenes) y `vsoma` (abre el escritorio). |
| **SOMA - Modo a prueba de fallos** | Lo mínimo, para cuando algo no arranca: los drivers con interruptor apagados (`soma.seguro`: WiFi, Ethernet, audio, ACPI ampliado, varios núcleos, brillo, red USB...), sin `/etc/init.sh` ni `/autoexec.cmd`, y en el pendrive a 1024×768. **Los archivos siguen a mano**: el disco USB se queda encendido (`soma.usbdisk=on`). La barra lo dice en ámbar: «SOMA · a prueba de fallos». |

- **Pendrive / T480s** (`grub/grub-t480s.cfg`): 5 s, como antes. Las tres entradas llevan `soma.maquina=t480s` (teclado español),
  como la entrada por defecto de antes, así que «Escritorio» arranca exactamente igual que antes. Todo lo demás está en el submenú
  **«Más opciones»**, sin perder ninguna: PC genérico (desde USB y desde RAM), T480s desde RAM, teclado español o inglés,
  resolución segura (1024×768) o nativa, un solo núcleo, el modo seguro de antes (sin tocar el pendrive: no se guarda nada) y la
  terminal a prueba de fallos.
- **QEMU** (`grub/grub.cfg`, `build/soma.iso`): antes arrancaba sin menú; ahora el menú sale 3 s. Las pruebas automáticas
  (`boot-smoke`, `hz-check`, `idle-check`, `fault-check`, `soak-check`, `cpu-matrix`, `sbx-check`, `killtest`, `web_bench`,
  `desk_bench`) arrancan QEMU con `-smbios type=1,serial=soma-auto` y GRUB, al verlo, no espera.

## Cómo funciona

- `src/core/arranque.h` (nuevo): lee la línea de órdenes de GRUB. `soma.inicio=terminal` → terminal; `soma.inicio=seguro` o
  `soma.seguro` (la entrada antigua o escrita a mano) → a prueba de fallos. Se pueden combinar (terminal a prueba de fallos).
- `src/core/kernel.c`: `arranque_modo()`; sin `init.sh` ni `autoexec` a prueba de fallos; en la terminal no se abre el escritorio
  (la orden `vsoma` lo abre cuando se quiera).
- `src/arch/x86_64/bootfb.c`: `soma.X=on` deja encendida la pieza X aunque esté `soma.seguro` (así el modo a prueba de fallos
  conserva el disco USB).
- La barra (`gui_horizonte.c`): «a prueba de fallos» en ámbar en lugar de «libre».
- `Makefile`: la ISO se rehace también cuando cambia `grub/grub.cfg` (antes solo si cambiaba el núcleo).
- AArch64 no usa GRUB: arranca siempre en el escritorio, como antes.

Del escritorio no se sale a la terminal (desde el 486, Esc ya no lo cierra): para la terminal, la entrada del menú; dentro del
escritorio sigue la aplicación Terminal.

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_arranque_492.c` (la línea de órdenes: 11 casos) y `tests/test_grub_492.py` (los dos menús: tres entradas en orden, opciones, por defecto el escritorio, el pendrive conserva todas las opciones de antes y el disco a prueba de fallos, las pruebas no esperan: 27 comprobaciones) | PASS |
| `grub-script-check` de los dos menús; `make t480s` y `make t480s-usb` | PASS |
| QEMU (ISO): el menú sale 3 s; «Terminal» → pantalla limpia con `help` y `vsoma`; `vsoma` abre el escritorio; «A prueba de fallos» → 1 núcleo, WiFi y brillo apagados, sin `init.sh`, disco del sistema en el pendrive, «SOMA · a prueba de fallos» en la barra | PASS |
| QEMU (`soma-t480s.iso`, q35): el menú principal y el submenú «Más opciones» | PASS |
| `make boot-smoke` x86_64 (3,5-4,0 s en reposo: no espera al menú) y AArch64 | PASS |
| `make hz-check` (los 15 escenarios, sin esperar al menú) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |
| Todas las pruebas del anfitrión (161) | PASS |

## En el ThinkPad (requiere make)

```
make t480s-usb
```

y copiar `build/usb/EFI` a la raíz del pendrive FAT32 (como siempre). No se ha probado todavía en el T480s real.

## Cómo se quita

`python3 parche_492_arranque.py --revertir` y `make`.
