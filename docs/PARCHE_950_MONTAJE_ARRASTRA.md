# Parche 950: arrastrar los vídeos a la línea de tiempo

<!-- SOMA_950_MONTAJE_ARRASTRA -->

Lo pidió el autor: «habilitar el arrastrado de los vídeos con el ratón de una parte a otra de la aplicación». La ventana decía
«Arrastra aquí tu historia» y no se podía.

## Cómo funciona

- **De la biblioteca.** Al mover el ratón con el botón apretado sobre un vídeo, una foto o una música, su miniatura va con el puntero.
  Sobre la línea de tiempo aparece la marca. `sitio_en()` decide dónde cae, y la usan igual el dibujo y el soltar: entra donde se ve.
- **Dónde entra.** `mj_hueco()` (montaje_core.c): delante de un clip si se suelta en su primera mitad, detrás si en la segunda.
- **De fuera.** `gui_arrastre.c` pregunta a Montaje qué haría con las rutas (`montaje_gui_encima`): «Añadir al montaje», «Poner de
  música» o «Abrir proyecto». Si algo de lo que se lleva no vale, no se acepta nada. Hasta 16 archivos, en su orden.
- **Fluido.** Lo que se lleva se dibuja encima de la copia de la ventana del 949: en cada movimiento se repone solo lo de debajo.
  Medido arrastrando: 267 vueltas del escritorio por segundo, 2,6 ms de media.

## La vista previa al añadir

Al poner un vídeo se veía lo anterior (o negro) hasta decodificar el primer fotograma, y eso competía con sacar la onda del sonido
y las miniaturas. Ahora la vista sabe de qué archivo es lo que enseña (`hecho_h`): si no es el del cabezal, sale la miniatura. La onda
va con prioridad de fondo y las miniaturas esperan a la vista.

## Pruebas

- `test_montaje_arrastra_950.c`: `mj_hueco` instante a instante, con y sin fundidos, y mover cada clip a cada hueco.
- `test_montaje_arrastra_950.py`: las rutas que llegan de Archivos (líneas vacías, `/big`, demasiado largas).
- En el sistema en marcha: insertar al principio, en medio y al final, mover, música, Esc y desde Archivos.
