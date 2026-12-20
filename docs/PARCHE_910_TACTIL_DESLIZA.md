# Parche 910 — Desplazar con un dedo en la pantalla táctil

<!-- SOMA_910_TACTIL_DESLIZA -->

Lo pidió el autor: desplazar el contenido de las ventanas (Archivos, el navegador, Consolas...) en vertical y en horizontal
arrastrando un dedo por la pantalla táctil, como en un iPad. Solo con el dedo: el ratón y el trackpad siguen exactamente igual.

## Qué cambia para quien lo usa

Dentro del contenido de la ventana de delante:

| Gesto | Antes (617) | Ahora |
|---|---|---|
| Arrastrar un dedo | arrastrar con el botón izquierdo (seleccionar texto, mover archivos) | **desplazar**: el contenido va pegado al dedo, arriba, abajo y a los lados |
| Soltar el dedo con velocidad | — | el contenido **sigue solo y frena** (inercia), como en un iPad |
| Tocar mientras sigue solo | un clic | **lo para**, sin hacer clic |
| Mantener 0,6 s y soltar | clic derecho (al llegar a 0,6 s) | clic derecho (al soltar) |
| Mantener 0,6 s y arrastrar | — | **arrastrar con el botón izquierdo**: seleccionar texto, llevar archivos a otra carpeta o ventana |
| Tocar | clic | clic |
| Dos dedos | rueda / clic derecho | igual |

- Si el dedo va claramente en un sentido (arriba-abajo o a los lados), el desplazamiento se queda en ese eje, para que un poco
  de temblor no mueva la página de lado. En diagonal se mueven los dos.
- El puntero se queda donde se puso el dedo: se desplaza lo que hay debajo (por ejemplo, la barra lateral de Archivos o la lista
  de consolas, y no la parte de al lado).

Fuera del contenido todo sigue como antes: la barra de título (mover la ventana), los bordes (cambiar el tamaño), la franja de
la derecha de la ventana (16 px, la barra de desplazamiento), la barra de SOMA, el dock, el panel de SOMA, las ventanas de
detrás (un toque las trae delante) y las aplicaciones donde arrastrar es hacer algo: Paint, Modelado 3D, Montaje,
Presentaciones, el visor de imágenes, el lector de PDF (arrastrar ya mueve la página), Ajustes (deslizadores), Partituras y
Consolas mientras se juega.

**Dónde desplaza un dedo:** Archivos (la lista y la barra lateral), el navegador (la página; no las pestañas ni la barra de
direcciones), Consolas fuera del juego (la biblioteca, la lista de consolas, las fichas, tu colección), la Hoja (filas y, a los
lados, columnas), Documentos, Wikipedia, Correo, Noticias, el chat, Agentes, Red, Descargas, El Minero, Contactos, Memoria,
Monitor del sistema, YouTube, la Calculadora (el historial), el Compresor, la Terminal, el Programador y el Bloc de notas.

**Orden:** `tactil deslizar off` vuelve al arrastre de antes con un dedo; `tactil deslizar on` lo devuelve. Se guarda en
`/etc/escritorio.conf` (línea `TACTIL deslizar off`; si está encendido, no se escribe nada). `tactil` cuenta además los
deslizamientos y explica los gestos.

## Cómo funciona

- **Los gestos** (`src/core/tactil.c`, puro y con prueba):
  - al poner el dedo se pregunta al escritorio, una vez, si ahí se desplaza (`zona`);
  - si sí y el dedo se mueve más de 14 px, el gesto pasa a «desliza»: cada fotograma manda cuántos píxeles se movió el dedo
    (`desx`, `desy` del evento), con el puntero quieto donde empezó;
  - la velocidad del dedo se mide con la hora a la que llegó cada fotograma de la pantalla (no con la hora a la que el escritorio
    los lee, que llegan en grupos); al soltar, si iba a más de 250 px/s y no estaba parado (90 ms), la inercia sigue un paso cada
    16 ms perdiendo un 0,3 % de velocidad por ms, hasta 25 px/s (un golpe de 4000 px/s recorre unos 1300 px en 1,6 s);
  - mantener 0,6 s en una zona que desplaza espera a ver qué pasa: soltar es clic derecho; moverse, el arrastre de siempre;
  - si el escritorio no da vueltas y la cola de eventos se llena, lo desplazado se suma al último evento: no se pierde.
- **El ratón** (`src/drivers/mouse.c`): guarda la hora de llegada de cada fotograma, pasa la zona del escritorio a los gestos
  (`mouse_tactil_zona_pon`) y acumula los píxeles por desplazar (`mouse_desliza_take`).
- **El escritorio** (`src/ui/gui_tactil.c`, incluido en `gui.c`):
  - `gui_tactil_zona`: la ventana de delante, su contenido sin la franja de la barra de desplazamiento, sin paneles abiertos, y
    las aplicaciones de la lista de arriba (Consolas y el navegador lo deciden ellos: `md_app_tactil_px`, `browser_tactil_zona`);
  - `gui_tactil_rueda`: convierte los píxeles en lo que entiende cada aplicación:
    - el **navegador** se mueve píxel a píxel (`browser_tactil_desliza`, sin la animación de la rueda); en el motor del núcleo
      también a los lados y las cajas con su propio desplazamiento. Con el motor aislado (`websvc`), si la página tiene cajas
      propias, va por la rueda para que lo decida el motor;
    - las demás reciben **muescas de rueda** con los píxeles que mueve una muesca en cada una (Archivos: las filas que salta según
      la vista; Consolas: media fila de la biblioteca, 30 px la lista de consolas, 40 px lo demás; la Hoja: 3 filas), guardando
      lo que sobra (`tactil_muescas`) para que un dedo lento también desplace y el total cuadre con el dedo;
    - **a los lados**, la Hoja mueve columnas (como Mayúsculas + rueda: `hoja_gui_rueda_horizontal`).

## Lo que queda

- En el navegador con el motor aislado, a los lados no: `w3_state` no lleva el ancho del documento (habría que añadirlo al ABI
  de `websvc`) y sin él no se sabe dónde parar.
- Las aplicaciones que se desplazan por muescas grandes (Archivos en iconos salta una fila entera) van a saltos de una fila:
  para ir pegadas al dedo al píxel tendrían que desplazarse por píxeles.
- Las ventanas modales (el panel de SOMA, Abrir con, los menús) aún no se desplazan con un dedo.
- En el ThinkPad: probar el tacto de la inercia y del umbral de 14 px con la pantalla de verdad.

## Pruebas

- `tests/test_tactil_910.c` (en `make test`, 27 comprobaciones): un dedo hacia arriba mueve el contenido lo mismo que el dedo sin
  clics y con el puntero quieto; el temblor no lo saca de su eje; a los lados y en diagonal; un golpe rápido sigue solo, frena y
  se para en menos de 3 s, como mucho un paso cada 16 ms; un toque para la inercia sin clic y el siguiente sí es clic; mantener y
  soltar es clic derecho; mantener y arrastrar es el arrastre de siempre; fuera de la zona y sin escritorio, todo como en el 617;
  la zona se pregunta donde empieza el dedo; con la cola llena no se pierde nada; dos dedos siguen siendo la rueda; píxeles a
  muescas guardando lo que sobra. `test_tactil_617` y `test_tactil_637` siguen pasando sin cambios.
- `tests/prueba_tactil_910.py` (QEMU, con la pantalla de mentira de `tests/tactil_falso.py`): se abre un texto largo en el
  navegador y un dedo que sube 400 px mueve la página 400 px; `tactil` cuenta un deslizamiento y ningún arrastre; con
  `tactil deslizar off` el mismo gesto vuelve a ser un arrastre; el sistema sigue vivo.
