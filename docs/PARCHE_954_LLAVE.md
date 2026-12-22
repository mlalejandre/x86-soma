# Parche 954: el pendrive se suelta y la pantalla se bloquea

<!-- SOMA_954_LLAVE -->

Dos pruebas de usuario: tirar del pendrive con un documento a medias, e intentar colarse con la pantalla bloqueada.

## El pendrive

SOMA ya aguantaba bien: no se cuelga, el documento sigue en memoria, guardar da un error claro y, al volver a conectarlo, se guarda. Faltaba
decirlo. `gui_llave.c` mira cada medio segundo si el USB se ha vuelto a explorar (es comparar un número). Si ha cambiado, un hilo comprueba
que el pendrive es el de SOMA; el escritorio no espera. Otro pendrive en su sitio no cuenta como que haya vuelto.

## La pantalla bloqueada

La contraseña aguanta: Alt+F4, Alt+Tab, la tecla Windows, F1, Ctrl+Y y Ctrl+Alt+Supr no hacen nada. Pero:

- `fb_present` dibuja los avisos y el historial del portapapeles encima de todo, también del bloqueo. Ahora `clip_tapa(1)` los calla y
  cierra el historial.
- Las esquinas redondeadas de la ventana activa se reponían en cada volcado, y asomaba una.
- La pulsación de Alt+F4 se quedaba apuntada. Ahora solo vale si es de hace menos de 0,7 s.

## Pruebas

`test_llave_954.py` ejecuta `gui_llave.c` con un USB de mentira: soltarlo, otro pendrive, que vuelva y quedarse sin memoria para el hilo. En
el sistema en marcha, quitando y poniendo el pendrive de QEMU.
