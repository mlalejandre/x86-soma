# Parche 637 — La pantalla táctil de verdad (ThinkPad)

<!-- SOMA_637_TACTIL_REAL -->

Arreglo pedido desde un ThinkPad con pantalla táctil: «los toques no funcionan aunque la pantalla táctil pone que está activa».
**Necesita `make`.**

## Qué pasaba

- La orden `tactil` decía «activada», pero eso era solo el interruptor (si SOMA le hace caso o no). No decía si había
  encontrado una pantalla ni si esta mandaba algo.
- Si la pantalla no aceptaba el modo multitáctil (el «Input Mode» que se le pide al arrancar), seguía en su modo ratón y mandaba
  los toques por su ratón de emulación, con otro número de informe. SOMA tiraba esos informes, y los toques no hacían nada.
  Ahora no se miraba ni si la pantalla lo había aceptado.
- La Melfas/LG que llevan los ThinkPad (T460s, T480s…) declara su Contact ID como constante: es un fallo conocido de su firmware.
  Linux lo corrige con `MT_QUIRK_FIX_CONST_CONTACT_ID`. SOMA se lo saltaba como si fuera relleno.

## Qué cambia

- **Ratón de emulación**: los informes del ratón de emulación de la misma pantalla también valen, como puntero absoluto (tocar =
  pulsar donde se toca). Si la pantalla no acepta el modo multitáctil, los toques funcionan igual.
- **Input Mode comprobado**: se mira si la pantalla lo acepta y, si no, se reintenta una vez.
- **Campos de dedo constantes**: los campos de un dedo que llevan uso de dedo (Tip Switch, Contact ID, X, Y, Contact Count) se
  leen aunque vengan declarados constantes. El relleno de verdad (sin uso) sigue fuera.
- **Descriptor más largo**: se lee hasta 2 KB (antes 1 KB).
- **`tactil` lo cuenta todo**:
  - si se le hace caso;
  - qué pantalla hay (o que no hay ninguna);
  - cómo es: dedos por informe, cuenta, Tip Switch, Contact ID, ratón de emulación, rangos;
  - si aceptó el modo multitáctil;
  - cuántos informes ha mandado (de dedos, de modo ratón, de otros, cortos) y el último en hexadecimal.
- **`tactil descriptor`**: además saca el descriptor de informe en hexadecimal, para mandarlo si una pantalla sigue sin ir.

## Pruebas

- `tests/test_tactil_637.c` (anfitrión, ASan): un descriptor como el de la Melfas (Contact ID constante, Input Mode, ratón de
  emulación):
  - se lee bien, con los ids de verdad;
  - un toque da un clic en su sitio;
  - en modo ratón también;
  - otros informes no se toman por dedos;
  - 20 000 descriptores al azar no rompen nada.

  `tests/test_tactil_617.c` sigue bien.
- `tests/prueba_tactil_637.py` (QEMU, con la pantalla de mentira de `tests/tactil_falso.py` y dos opciones nuevas):
  - con el Contact ID constante, un toque abre el centro de avisos y `tactil` lo explica;
  - si la pantalla rechaza el modo multitáctil, el toque llega por el modo ratón y abre lo mismo;
  - el descriptor sale entero.

  `prueba_tactil_617.py` sigue bien.

## Límites

- No hay un T480s con pantalla táctil para probarlo: lo probado es la pantalla de mentira con los fallos conocidos de la
  Melfas/LG. Si sigue sin ir, `tactil descriptor` (después de tocar la pantalla) dice dónde está el problema.
