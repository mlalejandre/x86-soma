# Parche 749: tus notas y tu descripción, con la letra de la interfaz

Marcador: `SOMA_749_NOTAS`. Último retoque de la hoja de ruta de la revisión de Consolas.

El 745 pasó los campos de una línea (buscador, ruta, dirección) a la letra de la interfaz. Faltaban los de varias líneas: «Tus notas» y «Tu descripción» seguían con la letra de ancho fijo, que se ve como de terminal.

## Qué cambia en `textfield.c` (solo si el campo pone `prop`)

- **Partir las líneas.** Se parte por el ancho medido de cada letra (`wf_width64`), no por columnas. Si una palabra no cabe, pasa a la línea siguiente, como antes.
- **Selección y cursor.** Se pintan donde está cada letra de verdad, no donde estaría con ancho fijo.
- **Clic y flechas.** Un clic coloca el cursor en la letra más cercana. Las flechas arriba y abajo van a la letra que queda más cerca en vertical (`pos_px`).
- Los campos sin `prop`, que son todos los demás de SOMA, no cambian.

## Pruebas

`test_mdapp_372` (+2):

- una nota larga ocupa varias líneas, menos que con ancho fijo;
- la flecha abajo baja una línea y la de arriba vuelve cerca de donde estaba.
