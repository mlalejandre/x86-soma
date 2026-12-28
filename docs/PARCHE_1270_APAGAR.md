# Parche 1270: «Apagar el equipo» apaga SOMA PC

<!-- SOMA_1270_APAGAR -->

Va encima del 1269. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

- **Apagar desde dentro apaga de verdad.** Con «Apagar el equipo» de un sistema de los 90, o con `FDAPM POWEROFF` en FreeDOS, la ventana de SOMA PC queda apagada, como si se pulsara su botón. Antes se quedaba en «ya puede apagar el equipo».
- **Un sistema parado gasta menos.** Los que avisan a la BIOS de que no tienen nada que hacer dejan descansar al equipo.

Lo hace la gestión de energía (APM 1.2) que traían los PC desde 1992. Está en el 486, el Pentium y el Pentium MMX. El 386 no la lleva, como los de su época.

## Si ya tienes Windows 95 instalado

Windows mira si hay APM al instalarse. Para que un Windows 95 ya instalado lo use: Panel de control, «Agregar nuevo hardware» y que lo busque él. Tiene que encontrar «Compatibilidad con administración avanzada de energía».

## Cómo está hecho

- `apm` (`src/apps/pc_bios.c`): INT 15h, 53h, y las puertas de 16 y de 32 bits para el modo protegido (F000:F860 y F868).
- `apaga` (`src/core/pc_abi.h`): la máquina avisa y la ventana apaga (`src/apps/pc_app.c`).

## Comprobado

- `test_pc_apm_1270`: presentarse, preguntar, descansar y apagar, por los tres caminos.
- FreeDOS 1.4 (`FDAPM INFO` y `FDAPM POWEROFF`) y KolibriOS (menú, «Shut down», «Power off», desde modo protegido) apagan el PC.
- **Sin comprobar**: Windows 95.

## Archivos protegidos

No toca ninguno.
