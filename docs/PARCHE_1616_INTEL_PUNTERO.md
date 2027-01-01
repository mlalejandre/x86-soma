# Parche 1616: el puntero, por hardware en la Intel

<!-- SOMA_1616_INTEL_PUNTERO -->

Va encima del 1615. Fase E de [GRAFICA_PLAN.md](GRAFICA_PLAN.md). **No se ha probado en el T480s: viene apagado. `pantalla puntero on` lo enciende y `off` lo quita.**

## Qué hace

La gráfica mezcla sola una imagen pequeña, el puntero, encima de la pantalla. Moverlo es decirle su posición: no se toca la memoria de la pantalla ni se espera a que el escritorio termine lo que esté haciendo.

## Por qué no le quita nada a la imagen

Los datos pasan al panel por un búfer de 892 bloques. El firmware del T480s le dio al plano de la pantalla los 446 primeros y el resto quedó sin dueño. Al puntero se le dan los 32 últimos. Si algún plano encendido los usara, SOMA no sigue.

## Las precauciones

- Las dos imágenes del puntero (64x64) van en el hueco que queda en la memoria reservada entre la primera pantalla y la segunda. No pisan nada.
- Al encenderlo por primera vez se prueba con una imagen transparente: el panel tiene que tomarla y no puede quedarse sin datos. La gráfica avisa cuando eso pasa, y SOMA lo mira.
- Si algo falla, se quita y el puntero lo pinta SOMA, como siempre.
- En un pánico se quita.

`pantalla controlador` dice cómo va y si el panel se ha quedado sin datos alguna vez.

## Pruebas

- `tests/test_intel_puntero_1616.c`, con la gráfica simulada (`tests/intel_simulada.h`): la imagen, el reparto, los casos en los que tiene que negarse, un panel que no obedece, uno que se queda sin datos y 20 000 movimientos.
- El camino de `fb.c` es el del 1604, que en QEMU se prueba con virtio-gpu.
