# Parche 386: la CI de GitHub en verde con Ubuntu 26.04 (gcc 15) y sin Pillow

La subida de los parches 384-385 (ejecución #52 del flujo CI) falló en cuatro trabajos. No era por esos parches: los
ejecutores de GitHub han cambiado por debajo.

| Trabajo | Qué falló | Por qué |
|---|---|---|
| Compilar y arrancar (aarch64) | `src/apps/contactos.c:43: writing 1 byte into a region of size 0 [-Werror=stringop-overflow=]` | `ubuntu-latest` es ya Ubuntu 26.04, con **gcc 15.2** (antes 13). gcc 15 no ve que `put()` nunca escribe fuera del búfer al meterla en `contactos_rev()` y, con `-Werror`, para |
| Compilar y arrancar (x86_64) | el mismo error | lo mismo, con el gcc 15 de x86_64 |
| Pruebas en host (macos-latest) | `test_pasarela_342: FALLO SVG: a un cliente que no lo anuncia se le da PNG` | el ejecutor de macOS ya no trae **Pillow** (ni cairosvg), así que la pasarela no puede pasar un SVG a PNG; la prueba lo exigía en vez de saltarlo |
| Pruebas en host (ubuntu-latest) | la misma prueba | Ubuntu 26.04 tampoco trae Pillow en el Python del sistema |

El trabajo del contenedor Docker (Debian, gcc 12) seguía en verde.

## Arreglos

- `src/apps/contactos.c`: `put()` lleva el índice en una variable local que siempre es menor que la capacidad, y escribe el
  final de cadena ahí. Hace lo mismo que antes; gcc 15 ya puede demostrar que no se sale.
- `tests/test_pasarela_342.py`: la comprobación de SVG a PNG se hace si hay Pillow o cairosvg; si no, se salta y lo dice
  (`(se salta) SVG a PNG: no hay Pillow ni cairosvg en este equipo`), como el resto de pruebas que dependen de Pillow.

## Cómo se ha comprobado

Se ha montado aquí un Ubuntu 26.04 («resolute») mínimo con `debootstrap` y, dentro, se han repetido los pasos del
workflow con su **gcc 15.2** y **Python 3.14**:

| Paso | Resultado |
|---|---|
| `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1` (y Raspberry Pi 5) | sin un aviso (antes: el error de `contactos.c`) |
| `size-check`, `boot-smoke` x86_64 y aarch64, `cpu-matrix`, `sbx-check`, `idle-check`, `fault-check` | todo OK |
| `tools/prueba_aarch64.py --sin-compilar` | 22 órdenes OK |
| `make ci` (pruebas STRICT=1 y auditoría estricta) | 0 fallos |
| las mismas pruebas **sin Pillow, sin QEMU y sin compiladores cruzados** (como el ejecutor de las pruebas en host) | 0 fallos (antes: el fallo de `test_pasarela_342`) |
| las pruebas con clang (como macOS) | 0 fallos salvo las del navegador y JavaScript que solo se exigen en Linux x86_64 (en macOS no se enlazan y se omiten), igual que en el parche 377 |
