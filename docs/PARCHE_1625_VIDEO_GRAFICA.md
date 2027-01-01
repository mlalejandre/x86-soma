# Parche 1625: los colores del vídeo, por la gráfica

<!-- SOMA_1625_VIDEO_GRAFICA -->

Va encima del 1624. Fase G de [GRAFICA_PLAN.md](GRAFICA_PLAN.md).

## Qué cambia

Un vídeo sale del decodificador en YUV: las luces a tamaño completo y los colores a la mitad. Hasta ahora, a pantalla completa, el procesador hacía esto con cada fotograma de 1080p:

1. Pasarlo a los colores de la pantalla: 8 MB escritos.
2. Copiarlo del proceso del reproductor al núcleo: otros 8 MB.
3. Copiarlo al plano que enseña la gráfica ([1617](PARCHE_1617_INTEL_PLANO.md)): otros 8 MB.

Ahora los fotogramas pasan en YUV, que ocupa 3 MB. Un programa de la gráfica les pone los colores y los deja en el plano. El procesador mueve **9 MB por fotograma en vez de 24** y no hace la conversión.

Son las mismas cuentas que las del reproductor, así que los colores son exactamente los de siempre.

## Cómo se enciende

Con la misma orden que los filtros del [1624](PARCHE_1624_FILTRO_GRAFICA.md): `pantalla filtro on`. Viene apagado. Antes de encenderse comprueba también este programa con un fotograma de 1920x1080, punto a punto.

Solo cuenta a pantalla completa, sin la barra ni el puntero encima. En ventana, todo como siempre. Al salir, el último fotograma se pasa a los colores de la pantalla una vez.

**Lo que no hace:** decodificar. El H.264, el H.265 y el VP9 los sigue abriendo el procesador. La gráfica tiene un motor para eso, pero es otro trabajo.

## Pruebas

- `tests/test_video_grafica_1625.py`: la función real del reproductor, la referencia del núcleo y el programa de la gráfica, en un intérprete, dan los mismos puntos en cinco tamaños, pares e impares.
- `tests/prueba_video_grafica_1625.py` (QEMU): un vídeo a pantalla completa con la conversión y sin ella. Mismos colores, y al salir la ventana enseña el último fotograma.
