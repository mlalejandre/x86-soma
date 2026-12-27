# Parche 1218: la ventana de SOMA PC, como un ordenador de verdad

<!-- SOMA_1218_PC_ASPECTO -->

Va encima del 1217. El plan está en [SOMA_PC.md](SOMA_PC.md).

Lo pidió el autor el 27-12.

## Qué hace

- **Los procesadores se ven**: apagada, la ventana enseña los seis ordenadores, cada uno con el dibujo de su microchip (el 8086 con sus patas, el 286 cuadrado, el 386 con su tapa dorada, el 486 morado, el Pentium y el Pentium MMX). Se pulsa uno y se enciende. En la lista de juegos, cada juego lleva el suyo.
- **La caja**: botón redondo de encendido con su luz, Reset, **Turbo** y un **marcador de MHz** de siete segmentos, verde. Con − y + (las flechas) se cambia la velocidad.
- **Turbo**: sin apretar, la máquina va como un AT de 8 MHz (el 8086, a 4,77). Vale para los juegos viejos que corren demasiado. También `abrir somapc turbo si` y `turbo no`.
- El marcador dice a cuánto va de verdad: si el equipo no da para la velocidad elegida, enseña la real.
- **Las unidades** tienen icono (disquete de 5¼ en el 8086 y el 286, de 3½ en los demás, disco duro y carpeta), luz al leer o escribir, tamaño y botón de sacar.
- **Arrastrar y soltar**: lo que se suelta en la ventana se copia en la carpeta compartida, que DOS ve como S:. Una imagen de disquete soltada sobre A: o B: se pone en esa unidad; una de disco duro, sobre C: con la máquina apagada. Pulsar S: abre la carpeta en Archivos. En la Terminal, `abrir somapc comparte RUTA`.

## Cómo está hecho

- `src/apps/pc_aspecto.[ch]`: el dibujo de cada pieza, a cualquier tamaño, con rectángulos, degradados y líneas. Sin imágenes ni logotipos.
- `src/apps/pc_suelta.[ch]`: la copia, con el motor de archivos de SOMA (`fop.h`) en su hilo. Si ya hay algo con ese nombre, se quedan los dos.
- La ventana va siempre con sus colores, también con el tema claro.

## Comprobado

- `tests/test_pc_app_1203.c`, en `make test`: elegir, encender, turbo, crear el disco, jugar y soltar archivos en cada sitio. Con una carpeta como argumento, deja capturas.
- En SOMA entero con QEMU (`tests/prueba_somapc_aspecto_1218.py`), con capturas: la galería, el 286, el Pentium MMX, el turbo y un archivo copiado a la carpeta compartida.
- **Sin probar**: arrastrar con el ratón de verdad (se ha probado lo que hace la ventana al soltar, no el gesto) y el T480s.

## Archivos protegidos

No toca ninguno.
