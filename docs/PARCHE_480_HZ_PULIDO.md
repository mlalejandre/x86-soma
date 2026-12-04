# Parche 480 · Horizonte: pulido visual (iconos en vez de texto) y la barra más ligera

Revisión visual de toda la serie con capturas reales en QEMU (1920×1080, 1024×768 y 800×600). Lo que cambia, siempre con
Horizonte encendido:

## Iconos en vez de texto

- **El icono de cada aplicación** (el vectorial del escritorio, con su color) aparece ahora en las fichas de la barra, en las
  filas de Inicio, en «Todo lo abierto», en la tira de Alt+Tab, en las pestañas de las pilas y en el título de cada ventana.
  Antes solo 10 de las 36 aplicaciones tenían icono ahí. Se rasterizan al tamaño exacto (14, 16, 18, 20 o 28 px, nítidos, sin
  escalar) la primera vez y se guardan (como mucho unos 100 KiB en total).
- **Los pies de Inicio y de «Todo lo abierto»** dibujan las teclas como teclas: `Intro` abrir · `▲` `▼` elegir · `>` orden al
  Terminal · `Esc` cerrar (antes: «Intro: abrir · flechas: elegir…» en texto).
- **El menú del clic derecho**: cada opción con su icono (los mismos dibujos que los botones del título: –, □, columnas,
  ■ parar, ✕ cerrar…).
- **Deshacer**: el botón lleva la flecha de deshacer.

## Que se entienda cada cosa

- **Etiquetas al pasar el ratón por la barra**: el campo («Abrir lo que necesites, buscar o preguntárselo a SOMA (tecla
  Windows)»), cada ficha (su nombre entero y qué hace un clic: «apartada: clic para traerla»), el hueco («Todo lo abierto»),
  SOMA («clic para hablar con ella · clic derecho para pararla»), la red (conectada / sin conexión · Ajustes), la hora
  (Calendario), la ayuda (F1) y apagar (Apagar, reiniciar o bloquear). Se quitan solas al salir de la barra.

## Rendimiento

- **La barra se guarda ya dibujada** y se reutiliza mientras no cambie nada de lo que enseña (fichas, hora, red, estado de SOMA,
  el ratón encima). Solo el orbe pequeño (que se mueve) se dibuja encima en cada fotograma.

| 10 ventanas flotantes (QEMU, `rendimiento` 12 s, dos medidas) | fotogramas/s | p50 | p95 | p99 |
|---|---|---|---|---|
| Horizonte apagado | 18 | 36 ms | 152–155 ms | 159–164 ms |
| Horizonte encendido, antes de este parche (479) | 16 | 38 ms | 173–180 ms | 198–302 ms |
| Horizonte encendido, con este parche | 18 | 36 ms | 153 ms | 165–167 ms |

Con este parche Horizonte cuesta lo mismo que el escritorio clásico.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_horizonte.c` | Iconos de las aplicaciones, pies de teclas, iconos del menú y de Deshacer, etiquetas de la barra, la barra guardada. |
| `src/ui/gui_ventanas.c` | Con Horizonte, el título lleva el icono de la aplicación. |
| `src/ui/gui.c` | Declaración. |

## Pruebas

| Prueba | Resultado |
|---|---|
| Los 14 escenarios de `make hz-check` (incluida la matriz de las 34 aplicaciones) | PASS |
| Capturas en QEMU: barra con iconos, Inicio con «calc», Todo lo abierto, menú del clic derecho, etiquetas (apagar, una ficha apartada), ayuda e Inicio a 800×600 | revisadas |
| Rendimiento con 10 ventanas (tabla) | igual que el clásico |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

Límite conocido: algunos iconos del escritorio pierden detalle a 14–16 px (Wikipedia se ve como un disco blanco); siguen siendo
distintos entre sí y el nombre va al lado.

## Cómo se quita

`python3 parche_480_hz_pulido.py --revertir` y `make`.
