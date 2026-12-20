# Parche 925: el panel de SOMA empieza con el saludo (SOMA_925_PANEL_SALUDO)

Petición: «eliminar del menú el logo de SOMA lista para ayudarte porque es una redundancia con la barra superior; en ese espacio,
el Hola. ¿Qué quieres hacer?, en lugar de ponerlo debajo del recuadro para escribir».

Desde el 921 el botón de SOMA de la barra (justo encima del panel) ya lleva el orbe, «SOMA» y lo que está haciendo. El panel lo
repetía en su cabecera. Ahora la cabecera es el saludo, «Hola. ¿Qué quieres hacer?», con la X de cerrar a la derecha; debajo, el
campo para escribir y las categorías, que suben (ya no hay saludo entre el campo y ellas).

Lo que SOMA está haciendo (pensando, escuchando...) se sigue viendo en el botón de la barra, encima.

Cambio en `src/ui/gui_panel.c` (`hzp_dib_cabecera` y `hzp_dib_apps`). Comprobado en QEMU (captura del panel abierto).
