# Parche 1279: El portátil, a toda su frecuencia mientras emula

<!-- SOMA_1279_FRECUENCIA -->

Va encima del 1278. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

Un emulador trabaja a golpes: unos milisegundos de cada dieciséis. En el perfil «equilibrado», el procesador del portátil lo toma por poco trabajo, no sube del todo su propia frecuencia, y cuando el programa emulado aprieta, no llega. Entonces SOMA PC bajaba los MHz.

Además los bajaba demasiado pronto: con un solo cuarto de segundo de apuro, y dejando libre un 15 % del tiempo por si acaso.

## Qué cambia

- **Con un ordenador emulado encendido** (SOMA PC o SOMA MAC), SOMA pide al procesador toda su frecuencia. Al apagarlo, vuelve al perfil de siempre. En el perfil «ahorro» no hace nada: ahí manda la batería.
- **Los MHz bajan más tarde y menos**: un apuro suelto se recupera después sin tocar nada, y cuando hay que bajar se deja libre solo un 8 %.
- **Se ve qué pasa**: `abrir somapc estado` dice a cuántos MHz va el procesador de verdad y cuánto trabaja. Por ejemplo: «El procesador de verdad: a 3400 MHz, ocupado al 45 %».

## Cómo está hecho

- `cpupower_empuja` (`src/arch/x86_64/cpupower.c`): preferencia 0 y la frecuencia base como mínimo, con Speed Shift.
- `pulso` (`src/user/pcsvc.c`): mide la frecuencia desde el propio proceso, con multiplicaciones encadenadas contra el contador de ciclos.
- `mide`, `perdona` y `ajusta` (`src/apps/pc_app.c`).

## Comprobado

- `test_pc_app_1203`: cuándo perdona, cuándo baja y dónde se queda.
- `prueba_somapc_1203` en QEMU: la medida de la frecuencia sale.
- **Sin comprobar**: Speed Shift no existe en QEMU. Cuánto gana el T480s hay que verlo en el T480s.

## Archivos protegidos

No toca ninguno.
