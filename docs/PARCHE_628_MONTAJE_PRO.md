# Parche 628 — Montaje (7): herramientas profesionales

<!-- SOMA_628_MONTAJE_PRO -->

Séptimo parche del editor de vídeo: lo que se echa en falta al trabajar en serio. **Necesita `make`.**

## Deshacer y rehacer

- **Ctrl+Z** deshace y **Ctrl+Y** (o Ctrl+Mayús+Z) rehace; también con los botones de la barra y las órdenes `montaje deshaz`
  y `montaje rehaz`. Vale para todo lo que cambia el proyecto, venga de la ventana o de una orden.
- Se guardan hasta 48 pasos. Los cambios seguidos en menos de 0,7 s (arrastrar un deslizador, por ejemplo) cuentan como uno.

## Formatos: horizontal, vertical y cuadrado

- En la barra, **16:9**, **9:16** (Shorts, Reels, TikTok) y **1:1**. La vista previa toma la forma del montaje.
- Cada clip tiene un **encaje** (en Ajustes): *Auto* (los vídeos enteros con bandas, las fotos llenando), *Llenar* (recorta para
  no dejar bandas) o *Ajustar* (entero, con bandas).
- Al exportar, **preajustes**: YouTube 1080p, Shorts 9:16 (1080×1920), Cuadrado (1080×1080) y Ligero 480p; tamaño (lado corto
  480, 720 o 1080), fotogramas por segundo y **calidad** normal o alta (más detalle, archivo mayor).
- Orden: `montaje formato [horizontal|vertical|cuadrado] 480|720|1080 [24|25|30]`, `montaje encaje <clip> auto|llenar|ajustar`,
  `montaje calidad normal|alta`.

## Moverse y marcar

- **J / K / L**: J retrocede 2 s, K para, L reproduce; L otra vez, al doble y al cuádruple (sin sonido).
- **↑ / ↓**: al borde de clip anterior o siguiente. **Inicio / Fin**, y **← / →** fotograma a fotograma (Mayús: un segundo).
- **Marcadores**: **B** pone uno en el cabezal (otra vez, lo quita); **[** y **]** van al anterior y al siguiente. Se ven como
  banderitas ámbar en la regla y se guardan con el proyecto (hasta 32). Orden: `montaje marca <ms>`.
- **Imán** (botón en la línea de tiempo o tecla **N**): al arrastrar el cabezal, el final de un clip o una música, se pega a los
  bordes de los clips, a los marcadores, a la música y al cabezal (una línea amarilla lo indica).

## Más

- **Autoguardado**: 8 s después del último cambio, el proyecto se guarda solo (Mi unidad/Proyectos o `/montaje` del almacén).
- **?** enseña los atajos de teclado.
- El proyecto se guarda en un búfer mayor (con sonido, color, marcadores y música caben los 64 clips).

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_montaje_628.c` (en `make test`, con ASan): formatos, encaje (llenar sin bandas, ajustar con bandas), marcadores, bordes, imán, archivo, 5 malos y 4000 operaciones al azar | 119 498 comprobaciones, 0 fallos |
| `tests/prueba_montaje_628.py` en QEMU: montaje vertical con dos vídeos 16:9 | 9 de 9: deshacer/rehacer por orden, sale a 720×1280, el clip «llenar» sin bandas y el automático con ellas, vista previa vertical, B pone un marcador y Ctrl+Z lo quita, autoguardado |
| `tests/prueba_montaje_624/626.py` y las pruebas del anfitrión 623/626/627 | siguen bien |
| `make ARCH=aarch64` | compila |

Lo siguiente: la IA (629): «SOMA, haz un montaje con los vídeos de ayer».
