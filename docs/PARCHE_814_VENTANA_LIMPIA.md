# Parche 814: una ventana recién abierta ya no desaparece al hacer clic en otro sitio

Marca: `SOMA_814_VENTANA_LIMPIA`.

## El fallo

A veces, al abrir un programa y hacer clic en otro sitio del escritorio sin haber tocado la ventana, la ventana desaparecía. Si se
había usado (por ejemplo, arrastrándola), no pasaba.

## Por qué

Ajustes (desde el icono de red) y el Calendario (desde el reloj) salen de la barra como **cajones** (507). Un cajón se recoge, es
decir, se cierra, con un clic fuera de él. Esa marca, `cajon`, va en el nodo de la ventana.

Al cerrar una ventana, la lista de ventanas se compacta pero no se borra. El hueco que queda libre al final conserva los datos de
la última ventana que estuvo ahí. `her_open_app` reutiliza ese hueco para la ventana nueva y ponía a cero el arrastre y el cambio
de tamaño, pero no `cajon`. Así, tras abrir y cerrar Ajustes o el Calendario desde la barra, la siguiente ventana que caía en ese
hueco **nacía como cajón**: un clic fuera la «recogía» (la cerraba) sin avisar. Arrastrarla la despegaba de la barra, y por eso
tocarla lo evitaba.

Lo mismo podía pasar con `max` (maximizada) y `col` (en una columna).

## El arreglo

`her_open_app` (`src/ui/gui_fotograma.c`) pone a cero `cajon`, `max` y `col` al crear la ventana. El cajón se marca después, en
`hz_cajon_sitio`, solo cuando de verdad se abre como cajón. Traer una ventana apartada copia su nodo entero y no cambia.

## Prueba

`tests/test_ventana_limpia_814.py` (en `make test`): la ventana nueva nace sin esas tres marcas, y solo `gui_cajon.c` marca una
ventana como cajón.
