# Parche 643 — Los programas grandes, fuera del núcleo

<!-- SOMA_643_PROGRAMAS_MODULO -->

Segundo paso de lo hablado en el 641. Hasta ahora los programas grandes de ring 3 iban comprimidos **dentro** de la imagen del
núcleo x86_64 (desde el 314), y también el modelo del traductor de órdenes (LCM). Cada vez que crecía uno de ellos, crecía el
núcleo. Ahora van en un **módulo de arranque**, `programas.mod`, que GRUB carga junto al núcleo, igual que `fuentes.srcfs` (607).
**Necesita `make`.**

| | Antes (641) | Ahora |
|---|---|---|
| Imagen del núcleo x86_64 | 41,0 MiB (43,6 % de 94 MiB) | 29,3 MiB (31,2 %) |
| `programas.mod` | — | 11,7 MiB |

## Qué lleva el módulo

`ia`, `vplay`, `websvc`, `voz`, `jsrun`, `cc` y `python` (los `.elf.z` comprimidos de `tools/progz.py`), y `lcm`, el modelo
del traductor de órdenes (sale de `src/agent/lcm_ordenes_pesos.inc`).

Formato (`tools/programas_mod.py`): `SOMAPRG1`, el número de entradas, el tamaño total, una tabla con nombre, desplazamiento y
largo, y los datos, cada uno alineado a 4096 bytes.

## Seguridad

- La herramienta escribe también `build/x86_64/gen/programas_huellas.h`, con la lista de entradas, sus tamaños y la **huella
  SHA-256** de cada una. El núcleo se compila con ella.
- Solo se acepta el módulo hecho junto a ese núcleo: tamaño total, cabecera y tabla tienen que cuadrar, y la primera vez que se pide una
  entrada se calcula su SHA-256 y se compara. Si no coincide, esa entrada no se usa nunca.
- Si GRUB deja el módulo por encima de 1 GiB (puede pasar con UEFI), se proyecta en solo lectura y sin ejecutar, como las
  tablas de ACPI.
- Después sigue lo de siempre: `progz` descomprime en el servicio aislado `zdec` y comprueba tamaño y huella del programa.

## Si falta el módulo

El sistema arranca igual. Se avisa una vez (`[PROGMOD] falta el modulo de arranque programas.mod...`). Esos programas dicen
que no están disponibles y no se ejecutan, y el traductor de órdenes se desactiva: todo va por el camino de siempre.

## Dónde va

- En la ISO (`boot/programas.mod`), en la imagen del T480s y dentro de `BOOTX64.EFI` del pendrive (`t480s-usb`). Por eso la
  actualización segura del 586 lo lleva consigo.
- `grub/grub.cfg` y `grub/grub-t480s.cfg` lo cargan en todas las entradas, con `module` o `module2`.
- aarch64 no cambia: allí los programas y el modelo siguen dentro de la imagen.

## Pruebas

- `tests/test_programas_mod_643.py` (en `make ci`) comprueba el formato, las huellas de la cabecera, la lectura del `.inc`,
  que no reescribe lo que no cambia y que rechaza nombres largos y arreglos mal formados.
- `sbx-check`: los seis programas salen del módulo y se descomprimen bien; la IA y el LCM también están y su huella es buena;
  una entrada que no está en la lista no se da; las copias dañadas siguen sin ejecutarse.
- `tests/prueba_programas_643.py` (QEMU): con el módulo, el LCM carga su modelo y Python, JavaScript y la IA funcionan. Con una
  ISO sin el módulo, arranca, lo dice, Python no se ejecuta y lo explica, y el resto sigue.
- Además: `prueba_progz_314`, `prueba_cc_265` y `prueba_ia_329`; arranque UEFI (OVMF, multiboot2) del T480s; `boot-smoke` en las dos
  arquitecturas; `size-check`, `fault-check`, `idle-check`, `cpu-matrix`, `soak-check` y `prueba_aarch64`.
- `prueba_ia_329` esperaba la salida de `ia estado` de antes de la línea «hilos de cálculo»; ahora acepta las dos.
