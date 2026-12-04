# Parche 475 · Horizonte (H07): tecla SOMA, tarjeta de rescate, Alt+Tab y la ayuda

Todo con Horizonte encendido. **No se toca `console.c`** (ni ningún archivo protegido).

## Tecla SOMA (Windows, u Option sola en el Mac)

- Como en el 472: abre Inicio desde cualquier sitio; otra pulsación lo cierra (también cierra «Todo lo abierto», los menús y
  la ayuda). Un toque corto de Alt hace lo mismo. La órbita clásica sigue en «Ver todas las aplicaciones».
- **Tarjeta de rescate**: si la ventana de delante es una aplicación que se queda el teclado, la tecla SOMA no abre Inicio
  encima, sino una tarjeta: «Estás en Consolas · Esta aplicación usa el teclado. Sigue abierta.» con **Volver** (Esc), **Ir al
  inicio**, **Todo lo abierto**, **Ayuda** y **Apagar**. Flechas, Intro y Esc. No pausa ni cierra la aplicación; el Esc que la
  cierra no llega al juego. Nunca con la pantalla bloqueada ni en los primeros pasos.

### Qué aplicaciones se quedan el teclado (comprobado en el código)

| Aplicación | Tarjeta | Notas |
|---|---|---|
| Consolas (`APP_MEGADRIVE`) | sí | jugando, el teclado es el mando y Esc es la pausa |
| SSH (`APP_SSH`) | sí | en la sesión todas las teclas van al equipo remoto, Esc incluido |
| Programas SOMA-LANG en ventana (`APP_SOMA_APP`) | sí | el programa lee el teclado |
| Terminal con `python` en marcha | sí | la entrada va al intérprete |
| Programas de usuario con la pantalla en exclusiva (`fb_user_exclusive`) | **no** | el escritorio no dibuja mientras el programa tiene la pantalla: la tecla SOMA no se puede atender sin tocar el driver. Su salida es la de hoy (terminar el programa). Las pulsaciones se atienden al volver, como antes. |

## Alt+Tab

Comprobado en el código: con Alt izquierda mantenida, Tab llega al bucle como `'\t'`, `console_ptt_state` dice que Alt está
abajo y la grabación de voz se descarta (Alt con otra tecla es un atajo, no un dictado). Así que:

- **Mantén Alt y pulsa Tab**: recorre las ventanas a la vista por uso reciente, con una tira de tarjetas (icono y nombre) en el
  centro; **al soltar Alt**, la elegida pasa delante. Esc (con Alt aún pulsada) cancela.
- Un Alt+Tab rápido (menos de 120 ms) no dibuja la tira: cambia a la anterior y ya.
- Con una sola ventana, Alt+Tab no hace nada (antes el Tab llegaba a la aplicación: el Terminal completaba una palabra).
- **Tab sin Alt** llega a las aplicaciones como siempre. Sin Horizonte, nada cambia.
- Vale igual en AArch64 con teclado USB (los dos caminos pasan por el mismo traductor de teclas).

## Esc

La regla del 472 sigue: el Esc que cierra una superficie de Horizonte (Inicio, la lista, un menú, la ayuda, la tarjeta, la tira
de Alt+Tab) se consume, y también los que lleguen en los 250 ms siguientes. Dentro de las aplicaciones Esc hace lo de siempre.

## Ayuda

Con Horizonte, **F1** y la **«?»** de la barra abren «Cómo se usa Horizonte»: una pantalla con ocho filas, cada una con su tecla
o su icono dibujado (vectorial): tecla SOMA, el campo y `>`, Alt+Tab, – □ ×, Deshacer, Todo lo abierto, hablar con Alt y Esc.
Abajo: «Más: la ayuda de SOMA» (la de siempre), «Recorrido de 2 minutos» y «Entendido». Sin Horizonte, F1 es la de siempre.
`escritorio ayuda` la abre desde la consola.

`escritorio horizonte on|off` espera ahora (como mucho medio segundo) a que el escritorio lo aplique, para que la orden
siguiente ya lo vea.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_horizonte.c` | Tarjeta de rescate, Alt+Tab, la ayuda de Horizonte, el dibujo de teclas. |
| `src/ui/gui.c` | La tecla SOMA pasa por la tarjeta; Alt+Tab; F1 con Horizonte. |
| `src/agent/shell_apps.c`, `src/ui/gui.h` | `escritorio ayuda`; `escritorio horizonte on|off` espera a aplicarse. |
| `tools/hz_recorrido.py` | Escenario `teclas`. |

## Pruebas

| Prueba | Resultado |
|---|---|
| Escenario `teclas` y el resto de `make hz-check` | PASS |
| QEMU: 20 Alt+Tab (pulsaciones de 30 y 200 ms) entre Terminal y Calculadora escribiendo una letra entre medias: 10 «a» en una y 10 «b» en la otra, ninguna perdida ni en la ventana equivocada; sin pastilla de dictado | PASS |
| QEMU: la tira de Alt+Tab con tres ventanas; Alt+Tab con una sola ventana no llega al Terminal | PASS |
| QEMU: tecla SOMA con Consolas delante → tarjeta; «Ir al inicio» → Inicio; con la Calculadora delante → Inicio; Esc doble rápido tras cerrar Inicio: la Calculadora no recibe el segundo | PASS |
| QEMU: F1 → «Cómo se usa Horizonte» | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

No probado: 100 Alt+Tab seguidos con Alt mantenida (el monitor de QEMU no puede mantener Alt entre dos Tab: cada `sendkey` suelta
las teclas); el dictado con micrófono real; teclado US (el código no depende de la distribución: Tab y Alt izquierda son la
misma tecla física).

## Cómo se quita

`python3 parche_475_hz_teclas.py --revertir` y `make`.
