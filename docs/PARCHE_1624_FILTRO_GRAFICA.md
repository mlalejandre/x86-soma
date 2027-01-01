# Parche 1624: los modos de imagen de Consolas, por la gráfica

<!-- SOMA_1624_FILTRO_GRAFICA -->

Va encima del 1623. Fase G de [GRAFICA_PLAN.md](GRAFICA_PLAN.md): el filtro CRT.

## Qué cambia

A pantalla completa, **Nítida, Líneas, CRT y LCD los puede hacer la gráfica**, con los programas del [1623](PARCHE_1623_INTEL_CALCULO.md). El juego sale de su proceso sin filtrar, la gráfica escribe la imagen ya filtrada en una de las tres del plano ([1617](PARCHE_1617_INTEL_PLANO.md)) y el panel la enseña.

- El procesador deja de filtrar y de copiar la imagen grande. Solo copia la pequeña del juego.
- **Se ve mejor**: el procesador filtra como mucho a 1280x960 y luego se estira. La gráfica filtra al tamaño en que se ve (1440x1080 en el T480s), así que las líneas y la máscara del CRT caen en puntos enteros del panel.
- Mientras la gráfica trabaja, SOMA duerme.

Suave ya lo estira el plano desde el 1617. Píxel art lo sigue haciendo el procesador. En ventana, todo como siempre.

## Cómo se enciende

Viene **apagado**: no se ha visto en el T480s. `pantalla filtro on` hace primero la prueba del 1623 y solo lo enciende si sale lo mismo que con el procesador, punto a punto. `pantalla filtro off` lo quita.

Si en algún fotograma la gráfica no contesta, ese y los siguientes los hace SOMA, y `pantalla controlador` dice por qué. También dice cuánto tarda cada fotograma.

`escritorio banco intel` enseña al final un tablero con el CRT durante cuatro segundos.

## De paso

- La reserva de datos del plano es siempre la de la imagen más ancha. Antes se calculaba con la primera que llegaba, y con una más ancha después el panel podía quedarse sin datos.
- Las páginas del plano se sacan de la caché del procesador al pedirlas.

## Pruebas

`tests/prueba_filtro_grafica_1624.py` (QEMU): los cuatro modos los enseña el plano sin que SOMA vuelque un fotograma; Píxel art y el modo apagado, no.
