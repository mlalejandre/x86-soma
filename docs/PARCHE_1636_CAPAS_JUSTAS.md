# Parche 1636: la transparencia, a la medida de la ventana

<!-- SOMA_1636_CAPAS_JUSTAS -->

Va encima del 1635.

Para mezclar la ventana de delante con lo que tiene debajo, el escritorio guarda dos capas: lo de debajo y lo último que mezcló. Eran del tamaño de la pantalla entera, 16 MiB a 1920x1080, aunque la ventana fuera la calculadora. Ahora son del tamaño de la ventana, con un octavo de más para no pedir memoria a cada paso al estirarla. Al pasar a otra ventana más pequeña, se cambian por unas justas.

Solo se nota con las ventanas por debajo del 100 % de opacidad. Lo que se ve es idéntico.

## Pruebas

- `tests/test_capas_1636.c`: 2700 ventanas de todos los tamaños, a medio salir por cualquier borde, con menús encima y por zonas, contra el algoritmo de antes escrito aparte. Y lo que gastan.
- `tools/pixeles_iguales.py --antes 'escritorio opacidad 60'`: siete pantallas idénticas a las del 1634.
