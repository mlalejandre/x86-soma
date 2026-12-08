# Parche 561 — Hilos que duermen hasta que se les avisa, y la espera del escritorio afinada

<!-- SOMA_561_HILOS_AVISADOS -->

Segundo parche de la fase 2. Tres cambios.

## 1. Un despertador para los hilos de servicio

`struct despertador`, `despertador_espera()` y `despertador_avisa()` (`src/core/thread.c`, `src/core/thread.h`), con el mismo
mecanismo sin carreras del 560 (`thread_sleep_aviso`). La espera borra el aviso al volver, antes de que el hilo mire su trabajo:
lo que llegue después vuelve a avisar.

- **«teclas»** (`src/arch/x86_64/backlight.c`, teclas de brillo, volumen y micrófono): miraba cada 20 ms si se había pulsado
  alguna. Ahora duerme hasta que `hotkey_post` le avisa, o hasta que toca guardar el brillo, como mucho 1 s. 50 despertares por
  segundo menos, y el aviso de volumen o brillo sale al instante (antes, hasta 20 ms después).
- **«memoria-app»** (`src/agent/memoria.c`, el trabajo de la aplicación Memoria): miraba cada 40 ms si había una petición. Ahora
  duerme hasta que `memoria_gui_pide` le avisa, como mucho 1 s. 25 despertares por segundo menos.

## 2. La espera del escritorio, sin despertares de sobra

- El bucle tenía otra espera de 1 ms al principio de cada vuelta (parche 484). Con todo quieto ya no se hace: la espera del final
  (560) ya ha dormido hasta el latido.
- El latido completo de seguridad de cada segundo (545) ya no cuenta como «algo ha cambiado». Con el escritorio vacío, el latido
  es cada 250 ms, y tras cada uno de seguridad el bucle pasaba ese cuarto de segundo durmiendo de 1 ms en 1 ms.

## 3. El toque del trackpad, igual de rápido

En modo absoluto, el trackpad convierte un toque en clic en la primera lectura después de su plazo (`syn_tick`). Mientras haya un
toque pendiente (`mouse_lectura_frecuente()`), el escritorio lee cada 1 ms, como antes, para que el clic llegue igual de pronto y
el botón no quede pulsado más tiempo.

## Medido (`tools/perfil_reposo.py`, QEMU TCG, quieto)

| | 559 | 560 | 561 |
|---|---|---|---|
| Escritorio vacío: despertares/s | 1.179 | ~410-590 | **242** |
| del escritorio | 991 | ~220-400 | **127** |
| CPU activa | 10-17 % | 9-10 % | **3 %** |
| Terminal: despertares/s | 1.171 | ~400-450 | ~305 |
| Navegador: despertares/s | 1.231 | ~500-535 | ~340 |

Lo que queda en reposo: el escritorio (125 por segundo, la espera de 8 ms), `netd` (40, la red se sondea), `httpd` (20),
`scrcapd` (20), `acpisci` (10) y la interrupción del reloj a 1 kHz, que no cuenta como despertar de un hilo pero sigue ahí.

## Lo que se ve y cómo responde

| Prueba (544 frente a 561) | Resultado |
|---|---|
| Hoja, Terminal, Notas, Imágenes, Navegador, YouTube, Programar, Ajustes, Captura | idénticas salvo lo que cambia entre dos ejecuciones del 544: la posición exacta del puntero, el reloj de Fecha y hora, las cifras de Sistema y el tiempo de carga del Navegador |
| Teclas de volumen (subir y silencio), captura a 1 s | el mismo aviso «Volumen: no hay salida de audio»; en la segunda, 36 píxeles de su desvanecimiento, porque ahora sale antes |

El movimiento del puntero no depende de cada cuánto se lee: no hay aceleración, y el único plazo (descartar un paquete a medias
tras 50 ms) usa la hora de llegada de cada byte.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/core/thread.c`, `src/core/thread.h` | el despertador |
| `src/arch/x86_64/backlight.c` | «teclas» con despertador |
| `src/agent/memoria.c` | «memoria-app» con despertador |
| `src/ui/gui.c`, `src/ui/gui_latido.c` | la espera del principio de la vuelta y el latido de seguridad |
| `src/drivers/mouse.c`, `src/drivers/mouse.h` | `mouse_lectura_frecuente()` |
| `tests/stubs_common.c`, `tests/test_memoria_glue_279.c` | sustitutos de `thread_sleep_aviso` y del despertador para las pruebas en el anfitrión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make ci` completo, salvo `fault-check pantalla`, que ya fallaba antes (`docs/PARCHE_538_*`).
- Aplicar sobre una copia limpia del 560, `--comprobar` y `--revertir` deja los archivos idénticos.
