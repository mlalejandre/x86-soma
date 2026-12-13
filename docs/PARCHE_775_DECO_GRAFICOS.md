# Parche 775: el Deconstructor completo (2): los gráficos que no se vieron (Game Boy)

Marca: `SOMA_775_DECO_GRAFICOS`. Segundo de la serie «el Deconstructor completo» (774 fue explorar por ramas y seguir el código).

## Lo que cambia

Hasta ahora solo eran gráficos editables los tiles que aparecían en la memoria de vídeo mientras se jugaba. Los de niveles a los
que no se llega, menús que no se abren o finales quedaban como `db`. Ahora, entre lo que no es código, ni tabla de saltos, ni otra
región, ni se ejecutó, se buscan zonas con forma de tiles:

- un tile de 2 bits por píxel son 8 filas de dos planos; en un dibujo de verdad los planos casi siempre van de la mano (iguales,
  uno vacío o lleno, uno contenido en el otro o sin píxeles en común), las filas cambian poco de una a otra y hay filas con
  varios píxeles;
- no lo parece un texto (casi todo letras) ni un mapa de tiles (números seguidos: 10, 11, 12...);
- una zona son al menos 8 tiles seguidos, con 3 de cada 4 que lo parecen (los vacíos no cuentan) y sin 3 seguidos que no; dentro
  de un banco. Como los tiles van seguidos desde el principio de la zona, que no tiene por qué caer en un múltiplo de 16, se
  prueban las 16 posiciones.

Cada zona sale como `tiles/parece_XXXXXX.png` (en cuatro grises, editable como los demás) y en el `.asm` como
`incpng "tiles/parece_XXXXXX.png", 2bpp, N    ; parecen gráficos: no se vieron al jugar`. Si alguna no lo era, no pasa nada: sin
tocarla vuelve a dar los mismos bytes (la ida y vuelta se sigue comprobando). `cobertura.txt` dice cuántos tiles y zonas son de
estos, y `LEEME.txt` lo explica.

Con 2048: ninguna zona de más (todos sus gráficos se ven al jugar). Midiéndolo sobre sus gráficos de verdad (como si no se
hubieran visto), la búsqueda encuentra 446 de sus 495 tiles; fuera de ellos, nada que no sea código.

## Cómo está hecho

`src/apps/deco_gb.c`: `teja_parece` (16 bytes: sí, no o vacío) y `parecen_graficos`, que marca el código (con `marca_codigo` del
774), las tablas, las regiones y lo ejecutado, y añade las zonas como regiones de gráficos antes de escribir la carpeta.

## Pruebas

`tests/test_deco_774.c` (en `make test`): el cartucho de prueba lleva en el banco 1 doce tiles de 2048 que nunca enseña (salen
como `tiles/parece_004100.png`), y al lado un texto y un mapa de tiles, que no salen.

## Lo siguiente de la serie

La Mega Drive con lo mismo (explorar por ramas, seguir el código del 68000 y los gráficos que lo parezcan), y luego una consola
por parche.
