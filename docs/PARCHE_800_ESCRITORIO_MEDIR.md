# Parche 800: medir el escritorio, y un solo sitio por el que se pinta una ventana

Marcador: `SOMA_800_ESCRITORIO_MEDIR`. Primero de la tanda que sale de la auditoría del escritorio (después del 799): antes de
cambiar nada, poder medirlo y demostrarlo.

## Lo que se añade

- **`escritorio medir`**, como `megadrive medir` para Consolas. La primera vez empieza; la segunda da el informe y lo guarda en
  `/usuario/medida_escritorio.txt`. El informe dice:
  - cada vuelta del bucle del escritorio: cuántas, cuánto trabajó (media, p95, peor; sin contar lo que durmió) y cuántas pasaron de
    16 ms (un cuadro de pantalla) y de 50 ms (se nota al mover el ratón);
  - qué parte del tiempo tuvo el escritorio ocupado el núcleo 0;
  - las recomposiciones enteras del escritorio y los volcados a la pantalla (veces, media, peor, total; puntos por segundo);
  - **cada ventana**: cuántas veces se pintó y cuánto tardó, de la que más tiempo se llevó a la que menos.
- **`make banco-escritorio`** (`tools/escritorio_banco.py`): un uso del escritorio siempre igual en QEMU. Abre Archivos, Terminal,
  Calculadora, Monitor y la Juegoteca, y durante 30 s mueve el ratón y gira la rueda con el monitor de QEMU, como lo haría una
  persona. Imprime el informe de `escritorio medir` y, de `escritorio latencia`, quién pidió las recomposiciones. Con
  `--guarda archivo` se compara antes y después de un cambio.
- **Un solo sitio por el que se pinta una ventana.** 168 sitios de `gui.c` llamaban a la función de pintar de cada aplicación por su
  cuenta, sin el recorte de la ventana ni la cuenta de CPU por aplicación del Monitor (089). Ahora todos pasan por
  `her_render_app_body` (con la macro `her_pinta_app(APP_…)`), como ya hacía la recomposición entera: es donde se mide, y el primer
  paso para que el bucle no tenga que conocer cada aplicación por su nombre (punto 1 de la auditoría). El Monitor del sistema reparte
  ahora ese tiempo entre las aplicaciones que de verdad lo gastan (antes contaba como «escritorio»).

## Lo primero que dice

En QEMU, con la Juegoteca delante y el ratón moviéndose (las cifras de QEMU son más lentas que en un equipo real; cuentan las
proporciones):

| | |
|---|---:|
| Núcleo 0 ocupado por el escritorio | 95 % |
| Vueltas de más de 50 ms | 282 de 1.307 |
| Recomposiciones enteras del escritorio | 391 (38,6 ms cada una), 362 pedidas por el latido |
| La ventana de Consolas, pintada | 1.301 veces (14,6 ms cada una): el 60 % del tiempo |

El latido del escritorio (cada 33 ms) recompone la pantalla entera si algo cambió desde el último, y la posición del ratón cuenta
como un cambio aunque esté dentro de una ventana. Además, cuando la ventana activa se pinta sola, el latido siguiente la vuelve a
pintar. Es lo que arregla el 801.

## Pruebas

- `tests/test_esc_medida_800.c` (en `make test`): las vueltas (media, p95, peor, largas), el tiempo ocupado, recomponer, volcar,
  las ventanas ordenadas de más a menos tiempo y en columnas (con nombres con tildes), aplicaciones fuera de rango, un informe sin
  vueltas, cortar el informe sin salirse y volver a empezar.
- `make pixeles-check` con las 33 aplicaciones (`PIX_TODAS=1`): todas idénticas punto a punto salvo las cifras en vivo del Monitor
  del sistema (CPU y memoria), que cambian en cada arranque.
- `make banco-escritorio`: el informe de arriba.
