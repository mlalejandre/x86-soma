# Parche 1026: sOMA tiene su botón en la barra del navegador, y lo que le escribes se edita como cualquier texto

<!-- SOMA_1026_PANEL -->

Lo que pediste tras probar los modos.

## Lo que cambia

- **El botón** (`ia_boton`, `g->ia_x`) va a la derecha del todo en la barra; el de descargas queda a su izquierda. Al pasar por encima, la línea de estado dice para qué sirve.
- **El campo** era una línea hecha a mano que solo sabía añadir y borrar por el final. Ahora es un `struct tfield` (`src/ui/textfield.c`), el mismo de las demás aplicaciones, con letra proporcional y varios renglones.
- **Las teclas**: con el foco en el campo, las flechas, Inicio, Fin, Supr y el texto se le dan antes que a los atajos del navegador. Los atajos con Ctrl siguen funcionando.
- **El portapapeles** (`browser_clip_op`) va al campo si tiene el foco. Antes, pegar con el panel enfocado no hacía nada.
- **El dictado** (`gui_dictado_alterna`, `gui_dictado_estado` en `src/ui/gui_voz.c`): un clic graba, otro transcribe. El texto entra por el teclado, como con Alt. Dos minutos como mucho.
- **El encargo** puede tener hasta 600 letras (eran 300).

## La flecha derecha

La flecha derecha y Ctrl+F llegan con el mismo código (6). El navegador abría «Buscar» con las dos. Ahora mira si era una tecla de las especiales.

## Pruebas

- `navegador modos` en QEMU: cuatro comprobaciones nuevas (texto con tildes, selección, cortar y pegar, clic, el botón).
- `tests/test_panel_1026.py`.

## Qué falta

- Probar el micrófono del campo en el T480s.
