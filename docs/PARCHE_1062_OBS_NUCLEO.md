# Parche 1062: observatorio: el núcleo de cálculo

<!-- SOMA_1062_OBS_NUCLEO -->

El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

Es la primera pieza del Observatorio (ver `docs/OBSERVATORIO.md`, que lo explica entero). Aquí están solo las cuentas, sin nada del
sistema: se prueban en el anfitrión.

- **Emisores**: una tabla de lo que se oye (Wi-Fi, Bluetooth LE y clásico), cada uno con su identificador, su intensidad suavizada
  (filtro de Kalman de una variable), cuántas medidas lleva y cuándo se le oyó por última vez. Aparece, desaparece y vuelve con
  histéresis, para que un hueco no cuente como una salida.
- **Distancia**: del modelo de pérdida con la distancia, `d = 10^((P0 - RSSI) / (10 n))`, con su margen. P0 y n dependen del entorno
  elegido (despejado, casa, paredes gruesas).
- **Giro**: al girar el equipo ocho posiciones, el cuerpo y la pantalla tapan más o menos a cada emisor; de ahí sale hacia dónde está.
- **Puntos de medida**: con el equipo en varios sitios conocidos, cada emisor se sitúa por mínimos cuadrados sobre las distancias.
- **Movimiento**: lo que tiembla la intensidad del router propio frente a su reposo.
- **Diario y agenda**: los apuntes (quién entró, salió o volvió, y cuándo) y los nombres que pone la persona, en texto.

## Archivos

`src/apps/obs_nucleo.h` y `src/apps/obs_nucleo.c`. Enteros solamente (en el núcleo de aarch64 no hay coma flotante) y sin memoria propia.

## El respaldo de las fuentes en el disco

En `ejecutar.py`, `apps/obs_` y `core/obs_` pasan a `SRCFS_LOW_PRIORITY`. La región SRCFS del disco es un respaldo «lo que quepa» (836) que se llena por orden alfabético: las fuentes del Observatorio van en `apps/`, delante de `core/`, y empujaban el corte hasta dejar fuera `core/mem.c`, que `tests/test_srcfs_pack.py` exige. Cediendo ellas primero, el respaldo queda como estaba. El módulo de arranque las lleva siempre, así que en SOMA se siguen pudiendo leer.

## Pruebas

`tests/test_obs_nucleo.c` (en `make test`): trazas simuladas con decimales contra las cuentas con enteros.
