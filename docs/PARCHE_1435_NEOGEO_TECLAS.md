# Parche 1435: las teclas de función del estudio no se pierden

<!-- SOMA_1435_NEOGEO_TECLAS -->

Va encima del 1434. En «Crear juegos», una pulsación corta de F6 a F11 podía no hacer nada: la ventana miraba si la tecla estaba bajada, y si se apretaba y
se soltaba mientras pintaba no se enteraba. En QEMU le pasaba a F9 (jugar) una de cada tres veces. En un equipo rápido tiene que ser mucho más raro.

El teclado cuenta ahora las veces que se aprieta cada tecla (`teclado_veces`, en `src/ui/console.c`) y el estudio mira si ha cambiado. Mantenerla cuenta una vez, y
lo que se pulsa con otra ventana delante no cuenta al volver.

## Pruebas

`tests/test_ng_1435.c`: la pulsación corta, la mantenida, dos seguidas, con otra ventana delante y la vuelta del contador. En QEMU,
`tests/prueba_neogeo_estudio_1411.py`, que fallaba a ratos por esto.
