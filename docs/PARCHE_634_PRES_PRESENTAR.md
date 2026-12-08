# Parche 634 — Presentaciones (3): presentar

<!-- SOMA_634_PRES_PRESENTAR -->

Tercer parche de Presentaciones: **presentar a pantalla completa**, con las transiciones, las animaciones paso a paso y la
**vista del orador**. **Necesita `make`.**

## Cómo se empieza

Hay tres maneras:

- en la ventana, el botón **Presentar** (desde la diapositiva elegida; con Mayúsculas, desde el principio) o **Ctrl+Intro**;
- la orden `presenta presentar [n]`.

Mientras se presenta, el escritorio no se dibuja: solo la diapositiva, ajustada a la pantalla sin deformarla.

## Durante la presentación

| Tecla | Qué hace |
|---|---|
| Espacio, Intro, → , ↓, Av Pág, N, clic | El siguiente paso de animación o, si no quedan, la siguiente diapositiva. Después de la última se sale. |
| Retroceso, ←, ↑, Re Pág, P | El paso anterior, o la diapositiva anterior ya completa. |
| Inicio, Fin | La primera o la última. |
| Un número e Intro | Va a esa diapositiva. |
| B, W | Pantalla en negro o en blanco. Otra pulsación, o avanzar, vuelve. |
| O | Vista del orador. |
| Esc | Sale. |

Si se avanza a media transición o a media animación, termina de golpe.

## Transiciones y animaciones

Las diapositivas **ocultas se saltan**. Cada diapositiva entra con su transición y su duración:

- **fundido**: mezcla las dos;
- **empuja**: la nueva empuja a la vieja hacia la izquierda;
- **barrido**: la nueva entra de izquierda a derecha con un borde suave;
- **zoom**: la nueva crece desde el 85 % mientras aparece;
- **corte**: sin transición.

Todas frenan al final.

Los elementos con animación entran en su paso, en 0,45 s: **aparece**, **fundido**, **sube** (desde 80 unidades más abajo) y
**zoom** (desde el 70 %). Lo hace el mismo dibujo del núcleo (`pr_pinta` con `struct pr_anim`), así que lo que se ve al
presentar es lo mismo que en el editor y en el PDF.

## Vista del orador (O)

- La diapositiva actual en grande, con un borde naranja.
- «Diapositiva n de N» y el paso.
- El **reloj** desde que se empezó.
- La **siguiente** en pequeño (o «Es la última»).
- Las **notas** en líneas que caben.
- Una línea con las teclas.

## Cómo está hecho

- El bucle está en `src/apps/pres_completa.c`. El escritorio lo llama cuando `pres_completa_pedida()` lo pide, igual que hace
  con el vídeo a pantalla completa.
- Usa tres búferes del tamaño de la diapositiva en pantalla (la vieja, la nueva y la mezcla), que se reservan al empezar y se
  devuelven al salir.
- Solo dibuja cuando algo cambia o hay una transición o animación en marcha; entre medias duerme 12 ms (2 ms durante una
  animación).
- El registro dice lo que pasa (`[PRESENTA] diapositiva 2 (empuja)`, `[PRESENTA] paso 1 de la diapositiva 2`…).

## Pruebas

`tests/prueba_pres_634.py` (QEMU, 13/13) usa cuatro diapositivas: una portada; una con «empuja» de 1,5 s y dos formas que entran
en los pasos 1 y 2; una oculta; y una con fundido y notas. Comprueba:

- en el registro: el inicio, la transición, los dos pasos, que se salta la oculta, la vuelta atrás y la salida;
- en las capturas:
  - que es pantalla completa;
  - la transición a medias, que no es igual ni a la primera ni a la segunda;
  - el paso 0, el 1 y el 2;
  - la vista del orador;
  - el negro con B;
  - que al volver la diapositiva está completa.
