# Parche 564 — El servicio de captura duerme hasta que le piden algo

<!-- SOMA_564_CAPTURA_AVISADA -->

Cuarto parche de la fase 2. El hilo `scrcapd` (capturas de pantalla y grabación) miraba cada 50 ms, sin grabar, si le habían
pedido algo: 20 despertares por segundo en reposo.

## El cambio (`src/core/scrcap.c`)

Sin grabar, duerme con el despertador del parche 561 hasta que le piden algo o hasta la hora de una captura con retardo, como
mucho 1 s. Le avisan las funciones que le piden trabajo: `scrcap_shot_async` (una imagen), `scrcap_start` (empezar a grabar, al
momento o con retardo), `scrcap_stop_async` (parar) y `scrcap_hotkey` (ImprPant y Control+ImprPant). Grabando, todo sigue igual.

Como ya no espera a su siguiente vuelta, la captura se hace en cuanto se pide (antes, hasta 50 ms después).

## Medido

| | 563 | 564 |
|---|---|---|
| Despertares de `scrcapd` en reposo | 20 por segundo | ~1 por segundo |

## Lo que se ve

| Prueba (544 frente a 564) | Resultado |
|---|---|
| Captura: P (imagen con retardo de 3 s; sin almacén, sale el aviso de error), capturas cada segundo hasta el aviso | idénticas |
| ImprPant desde el escritorio | idénticas |
| La misma prueba de Captura, a los ~10,7 s | el aviso, que dura 7 s, ya ha caducado en el 564 y en el 544 aún no: aparece hasta 50 ms antes y la captura cae justo en el límite |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/core/scrcap.c` | el despertador y sus avisos |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make ci` completo, salvo `fault-check pantalla`, que ya fallaba antes.
- Aplicar sobre una copia limpia del 563, `--comprobar` y `--revertir` deja los archivos idénticos.
