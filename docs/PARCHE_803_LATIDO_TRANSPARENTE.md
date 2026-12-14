# Parche 803: con transparencia, el latido tampoco recompone si nada cambió

Marcador: `SOMA_803_LATIDO_TRANSPARENTE`. Sale de una medida en el ThinkPad del autor: 475 s, unas 35 ventanas abiertas y las
ventanas translúcidas.

## Qué pasaba

`escritorio medir` y `escritorio latido` en el ThinkPad:

- **Ningún latido se ahorró la recomposición:** 16.842 completos y 0 solo de la barra. El motivo del último: «transparencia».
- **Todas las ventanas se pintaban enteras en cada uno:** 51.771 ventanas pintadas enteras, 0 solo lo que se ve.
- **El coste:** 19.383 recomposiciones enteras, 17.272 de ellas del latido. El escritorio daba 244 vueltas por segundo y ocupaba
  el núcleo 0 el 64,5 % del tiempo, con el equipo en reposo.

Desde el 545, la transparencia impedía la firma del latido (`gui_latido.c`): con las ventanas translúcidas, cada latido (unos 14
por segundo) recomponía el escritorio entero aunque no cambiara nada. El documento del 545 no daba el motivo; era prudencia.

## Lo que cambia

- **Con transparencia también hay firma.** La ventana activa se mezcla al volcar con el fondo guardado en la última recomposición
  (`fb_tr`), que no cambia si no cambia nada de la firma. Las de detrás se mezclan al recomponer. La opacidad y «la activa opaca»
  ya iban en la firma (`her_bc_gen`). Si no cambió nada, el latido solo repinta la barra, como con las ventanas opacas.
- **Sin el atajo del 801 para una ventana translúcida que se pinta sola.** El 801 ponía la firma al día cuando la ventana de arriba
  se pintaba sola. Translúcida, eso no vale: su mezcla en el búfer se rehace solo donde cambia el valor, y con las esquinas
  redondeadas. En la comparación salían unos miles de puntos de 1 o 2 tonos distintos y alguna esquina. Así que el latido
  siguiente la recompone entera, como antes. `escritorio latido` lo cuenta como «transparencia». Con «la ventana activa opaca»
  de Ajustes, el atajo sigue.
- **Con transparencia no se saltan las ventanas tapadas** (el 519). Eso no cambia: a través de una ventana translúcida se ve lo
  de debajo.
- **Para medir y probar:**
  - `escritorio opacidad N` (40 a 100; no se guarda, para guardarla está Ajustes).
  - `make banco-escritorio` admite ahora `--quieto` (en reposo, sin mover el ratón), `--ventanas a,b,c` (otras ventanas) y
    `--fotos DIR` (guarda las dos capturas de `--compara`).

## Lo medido

`make banco-escritorio` en QEMU, las ventanas al 85 % de opacidad, 30 s en reposo. «Antes» es `escritorio latido off`, que con
transparencia hace lo mismo que antes de este parche:

| | antes | con el 803 |
|---|---:|---:|
| Núcleo 0 ocupado por el escritorio | 60,2 % | 11,3 % |
| Vueltas por segundo | 229 | 132 |
| Trabajo medio de cada vuelta | 2,67 ms | 0,86 ms |
| Recomposiciones enteras | 449 | 61 |
| Latidos solo de la barra | 0 | 340 |

El «antes» se parece a lo medido en el ThinkPad: 244 vueltas por segundo y 2,65 ms. Las 61 recomposiciones que quedan son del
Monitor del sistema, que cambia cada segundo y se ve a través de Consolas.

Con el ratón moviéndose sin parar por Consolas, la ventana de arriba se pinta sola en cada latido, así que con transparencia se
gana poco. Repintar solo lo que cambia en ese caso necesita que la mezcla translúcida se haga al volcar sin tocar el búfer; queda
para otro parche.

## Pruebas

- `make banco-escritorio BANCO_ARGS="--compara --ventanas 'archivos,terminal,calculadora,megadrive ventana' --antes
  'escritorio opacidad 85'"`: idéntica, punto a punto, a la pantalla de un latido completo fuera de la barra. Sin el Monitor,
  porque sus cifras cambian solas y se ven a través de las ventanas; con él salen esas diferencias, que son de verdad.
- `tests/test_latido_803.py`: las dos reglas, la orden y las opciones del banco.
- `make pixeles-check` con las 33 aplicaciones.
