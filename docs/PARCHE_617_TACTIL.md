# Parche 617 — Pantalla táctil

<!-- SOMA_617_TACTIL -->

Cuarta de las tareas finales. SOMA ya entiende las pantallas táctiles USB: la del T480s con pantalla táctil (una LG «in-cell» con
controlador Melfas, que va por USB dentro del portátil, como en el T460s), cualquier pantalla o monitor táctil USB que siga el
formato de Windows, y los punteros absolutos como la tableta de QEMU.

## Gestos

| Gesto | Hace |
|---|---|
| Tocar | Clic izquierdo donde se toca |
| Tocar y arrastrar | Arrastrar con el botón izquierdo (mover ventanas, seleccionar texto, barras de desplazamiento) |
| Mantener pulsado 0,6 s | Clic derecho (menús) |
| Tocar con dos dedos | Clic derecho |
| Dos dedos arriba o abajo | Desplazar (rueda), como en un móvil: el contenido sigue a los dedos |

El cursor salta a donde se toca; todo lo demás (ventanas, barra, cajones, aplicaciones) funciona sin cambios, porque la pantalla
táctil se convierte en las mismas órdenes que un ratón.

## Cómo funciona

- **Reconocerla** (`src/arch/x86_64/xhci.c`):
  - de cada interfaz HID que no es un teclado se lee el descriptor de informe;
  - es una **pantalla táctil** si tiene una colección *Touch Screen* (página Digitizer) con dedos (*Finger*: *Tip Switch*,
    *Contact ID*, X, Y);
  - es un **puntero absoluto** si tiene un ratón con X e Y absolutas (lo que hace la tableta de QEMU, que dice ser un ratón: antes
    se leía como movimiento relativo).
  - Si el dispositivo tiene *Input Mode* (colección *Device Configuration*), se le pone a 2 con SET_REPORT para que mande los dedos
    y no un ratón de emulación.
  - La orden `usb hid` cuenta las pantallas táctiles.
- **Informes** (`src/core/tactil.c`):
  - cada informe se convierte en un fotograma de contactos;
  - vale el **modo híbrido** de Windows: varios informes por fotograma, con el número de contactos en el primero;
  - los dedos levantados no cuentan.
- **Gestos**:
  - se calculan en el hilo del escritorio al leer el ratón, también la pulsación larga sin informes nuevos;
  - la posición absoluta se convierte en el movimiento relativo que espera el escritorio, sabiendo dónde está el cursor, y sin la
    velocidad del puntero.
- **Orden `tactil`**: dice si está activada y cuántos toques, arrastres, clics derechos y desplazamientos ha habido.
  `tactil off` hace que no se le haga caso (por ejemplo, si la pantalla está rota y da toques falsos).

## Qué no hay todavía

- **Pantallas táctiles por I2C** (I2C-HID): las llevan otros portátiles; el T480s no.
- **Lápiz** (colección *Pen*).
- **Gestos de pellizco** para ampliar.
- **Teclado en pantalla**.

## Pruebas

- `tests/test_tactil_617.c` (en `make test`):
  - descriptores: el de una pantalla multitáctil de estilo Windows (dos dedos por informe, *Contact Count*, *Input Mode* y un ratón
    de emulación), el de la tableta de QEMU, y un ratón normal, que no debe valer;
  - las posiciones de cada campo y el informe de *Input Mode*;
  - el modo híbrido;
  - todos los gestos: toque, arrastre, pulsación larga, desplazamiento con dos dedos, toque con dos dedos y dos dedos quietos (que
    no deben hacer nada).
- `tests/prueba_tactil_617.py` (QEMU):
  1. **Pantalla multitáctil de mentira** (`tests/tactil_falso.py`, por usbredir, con los identificadores de Melfas):
     - SOMA la reconoce y le pone el modo multitáctil;
     - un toque en la campana de la barra abre el centro de avisos;
     - el arrastre, la pulsación larga y los dos dedos llegan como arrastre, clic derecho y rueda.
  2. **Tableta de QEMU** (`usb-tablet`) con eventos absolutos por QMP: un clic en la campana abre el mismo cajón.
  
  Además, un ratón y un teclado USB normales siguen igual.
