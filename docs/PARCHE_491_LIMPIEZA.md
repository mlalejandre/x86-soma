# Parche 491 · Fuera el código heredado del escritorio clásico

Petición del propietario: «limpiar todo el código de las funciones, variables, etc. heredado del entorno clásico de SOMA, sin que
se afecte la funcionalidad de ninguna aplicación ni función».

El 489 quitó el escritorio clásico de la pantalla, pero dejó en el código lo que aún tenía alguna referencia. Este parche lo
recorre entero: lo que solo servía al escritorio clásico se quita, y lo que sigue haciendo algo se queda con un nombre que dice
lo que hace. Unas **1750 líneas menos** (271 añadidas, 2014 quitadas, en 31 archivos).

## Qué se ha quitado

- **Iconos en órbita** (`gui_iconos.c`, `gui_ventanas.c`, `gui.c`): su rejilla y escala, la animación de aparición, el arrastre
  de iconos, las posiciones guardadas, el «toque» que abría una aplicación desde un icono y el estado que los mostraba
  (`her_icons_visible`, `her_icons_anim_phase`, `her_dock_pending_open`...). Nada de eso se podía ver desde el 489.
- **Los botones de apagar y reiniciar del escritorio** y el **cuadro de estado arrastrable** (hora, batería, red, audio): eran del
  escritorio clásico. La barra sigue leyendo la hora, la batería y la red de la misma función (`hst_leer`).
- **La órbita de las ventanas apartadas**: seguía activa aunque invisible. Un clic en un punto vacío del escritorio, justo donde
  habría estado el icono de una ventana apartada, la traía; arrastrarla al centro la cerraba; y el clic derecho ahí abría su menú.
  Ahora un clic en el escritorio vacío no hace nada inesperado. Las ventanas apartadas se traen y se cierran desde su ficha en la
  barra (como desde el 471).
- **El vórtice** (`gui_minimizar.c`): al cerrar una ventana se calculaban 256 partículas que ya no se dibujaban. Cerrar es ahora
  directo (lo mismo que veía el usuario). El aviso de «cambios sin guardar» de una ventana apartada ya no habla del agujero negro:
  «Vuelve a cerrarla antes de 8 s para cerrar sin guardar».
- **La capa de fondo guardada** (la del 207) y la **zona tapada por la ventana** (153): servían para no recalcular el orbe. Medido
  con una ventana abierta antes de quitarla: 0 repintados reutilizados de 399. `orbe capa` dice ahora que ya no existe.
- **La ruta de teclas del orbe de fondo** en el bucle del escritorio (unas 120 líneas que no se podían alcanzar: desde el 484 las
  letras en el escritorio vacío abren el panel de SOMA).
- **La ayuda (`ayuda.h`)**: los consejos al iniciar, la bienvenida y el ajuste `/etc/ayuda.conf` (ya sin uso tras el 490). Las
  filas de la ayuda rápida llevan directamente los textos de Horizonte (antes se sustituían al dibujarlas).
- `/etc/escritorio.conf` solo guarda `BARRA arriba|abajo`; las líneas antiguas (iconos, `TAMANO`, `GADGET`, `ORBE`, `HORIZONTE`,
  `PANEL`) se ignoran al leer y desaparecen al guardar.
- Variables, constantes y funciones sueltas que ya no usaba nadie: `her_summon_on`, `her_angle`, `her_cursor_should_show` (siempre
  1), `her_min_phase`, `soma_vortex_boost`, `her_rand`, `g_soma_win_tok`, `her_desk_guardar_pedido`, las constantes del dock, el chat
  antiguo dibujado a mano, `her_win_hit`, `her_anim_halt`, `her_pr_raton`...

## Qué cambia de nombre (mismo comportamiento)

| Antes | Ahora |
|---|---|
| `src/ui/gui_vortice.c` | `src/ui/gui_estado.c` (matemáticas y estado de la respuesta de SOMA) |
| `her_close_target_window_vortex` | `her_close_window` |
| `her_kill_minimized_vortex` | `her_close_minimized` |
| `her_close_current_app_vortex` | `her_aparta_activa` (Esc en una aplicación que no lo usa: aparta su ventana) |
| `her_fit_window_to_orbit`, `her_orbit_radius_x`, `her_place_window_corner` | `her_win_tam_inicial`, `her_win_margen_x`, `her_win_esquina` (mismas cuentas) |
| `her_min_dock_index` | `her_catalogo_indice` |
| `HZA_ORBITA` | `HZA_TODAS` («Todas las aplicaciones» en el panel) |

Los textos de algunas aplicaciones que decían «el orbe» para referirse a SOMA dicen ahora «SOMA» o «el panel de SOMA» (Ajustes,
Agentes, Noticias, Calculadora, Maquetador, Procesador de textos, Correo). `src/agent/shell.c` está protegido: la ayuda de la
orden `orbe` no se toca.

## Rendimiento (QEMU, 1920×1080, 2 núcleos, Monitor y Bloc de notas abiertos, tecleando)

| | 490 | 491 |
|---|---|---|
| Fotograma del escritorio (`orbe`, media de 60) | 35,4 ms (fondo 5,6) | 33,2 ms (fondo 3,7) |
| Fotogramas por segundo con movimiento (`rendimiento`) | 22 | 24 |
| Tecla o ratón → pantalla, p95 / máx. | 31 / 89 ms | 18 / 31 ms |

Una sola medida de cada uno (orientativa): lo importante es que nada empeora.

## Pruebas

| Prueba | Resultado |
|---|---|
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` (sin funciones, variables ni constantes sin usar) | sin avisos |
| `make boot-smoke` en x86_64 y AArch64 | PASS |
| `make hz-check`: los 15 escenarios (barra arriba y abajo, Todo lo abierto, teclas, columnas, pilas, estabilidad con 25 idas y vueltas de la barra, el panel...) | PASS |
| `tests/test_ayuda_294.c` (reescrita para la ayuda rápida: 22 comprobaciones, entre ellas que ningún texto habla de la órbita ni del agujero negro) y `test_ayuda_maquina_294` | PASS |
| QEMU a mano: arranque con el panel; clic derecho en el escritorio vacío (no pasa nada); Bloc de notas con cambios → apartar → «Cerrar» en su ficha avisa → otra vez en 8 s, se cierra; Monitor → Esc lo aparta a la barra; F1 y la ayuda rápida | PASS |
| Todas las pruebas del anfitrión (160) | PASS |

## Cómo se quita

`python3 parche_491_limpieza.py --revertir` y `make`.
