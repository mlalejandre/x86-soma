# Parche 760: las carátulas de la Juegoteca, al momento

Marcador: `SOMA_760_CARATULAS_YA`.

## Qué pasaba

Al desplazarse por la Juegoteca, las carátulas tardaban segundos en aparecer. No era el dibujo: era el disco.

- Desde el 739, cada carátula ya preparada era una **miniatura en su propio archivo** (`/usuario/.consolas/miniaturas/<hash>.smi`),
  y para pintarla se preguntaba al disco cuatro veces: el tamaño del original (en la carpeta de carátulas, con miles de
  archivos), el tamaño de la miniatura y dos veces más para leerla (en una carpeta con otros miles).
- En el exFAT de Mi unidad, buscar un nombre en una carpeta la recorre entera, **sector a sector**. En el T480s, Mi unidad está
  en el pendrive: cada búsqueda eran cientos de lecturas por USB.
- En memoria solo cabían 80 carátulas (dos pantallas y media): al volver hacia arriba, otra vez al disco.

Medido con `make banco-caratulas`: el código de verdad sobre el exFAT de verdad, en un disco en memoria que cuenta las lecturas,
con una cuadrícula de 8 × 4 tarjetas, como en la Juegoteca, y una sesión nueva después de una primera visita.

| | antes | ahora |
|---|---:|---:|
| 600 carátulas: lecturas a esperar por fila nueva | 2.160 órdenes, ~2 MB | 3 órdenes, 28 KB |
| 2.000 carátulas: lecturas a esperar por fila nueva | 6.780 órdenes, ~4 MB | 1 orden, 8 KB |
| Filas que hacen esperar, bajando por las 2.000 | 247 de 247 | 1 (la primera) |
| Filas que hacen esperar al volver a subir | 240 de 247 | 0 |
| En el pendrive (~0,3 ms por orden, 40 MB/s) | ~2 s por fila | ~1 ms por fila |

Antes, el coste crecía con el número de carátulas, porque las carpetas eran más grandes. Ahora no depende de cuántas haya.

## Lo que cambia

1. **Un álbum en vez de miles de archivos.** Todas las tarjetas ya hechas, a su tamaño exacto, van seguidas en un solo
   archivo, `/usuario/.consolas/caratulas.alb`. Al lado, un índice pequeño, `caratulas.idx`, que se lee una vez por sesión. Pintar
   una carátula es una lectura del álbum: no se busca en ninguna carpeta grande ni se pregunta por el original.
   - Formato: el álbum, «SALB» y la versión; detrás, las tarjetas en RGB565 con una trama fina, para que no se vean escalones en
     los degradados. El índice, «SIDX» y la versión; detrás, un registro de 28 bytes por tarjeta: dos hash de la ruta, el tamaño
     del archivo de la carátula, dónde empieza, el tamaño de la tarjeta y el de la imagen que cabe en ella, y una suma de control.
   - Los dos archivos solo crecen: se añade al final con `unid_anadir`. Si se corta la luz a medias, el registro que no cuadra
     se ignora (esa tarjeta se rehace) y lo que se añade después queda alineado.
   - La de la lista (76 × 98) sale de la de la cuadrícula, sin decodificar. La grande de la ficha sigue saliendo del original.
   - Las miniaturas `.smi` del 739 se siguen leyendo una vez, para pasarlas al álbum, pero ya no se escriben.
2. **Más memoria para las carátulas.** La caché crece con la RAM: en el T480s, 192 MB, unas 1.500 tarjetas, frente a las 80 de
   antes. Se busca por una tabla, no recorriéndola entera.
3. **Por delante del desplazamiento.** La ventana pide con prioridad las dos filas de debajo de lo que se ve y la de encima. En
   reposo pide poco a poco el resto de la lista, solo del álbum y solo si hay sitio, sin sacar nada de la caché. Lo que se ve va
   siempre primero, y lo pedido por adelantado no obliga a repintar la ventana.
4. **Cuando una carátula cambia.** Si SOMA reescribe una carátula en el mismo sitio (al elegir una imagen tú, o una descarga
   encima de otra), se olvida su versión del álbum (`jtc_olvida`), y se apunta en el índice antes que la nueva. Si las cambias
   por fuera de SOMA con el mismo nombre, `megadrive caratulas rehace` empieza el álbum de cero. `megadrive caratulas` dice
   cuántas hay preparadas en el álbum.

## Pruebas

- `tests/test_caratula_698.c` (en `make test`), con un apartado nuevo:
  - la primera vez se decodifica y queda en el álbum; en la sesión siguiente sale de él, sin decodificar y sin preguntar por
    el original, con el color correcto;
  - la de la lista sale de la de la cuadrícula; la de la ficha no entra en el álbum;
  - un corte de luz a medias en el índice y en el álbum;
  - una carátula reescrita no vuelve nunca, tampoco en la sesión siguiente;
  - el álbum de cero;
  - el orden: primero lo que se ve, después lo de cerca y después lo de reposo;
  - con la caché llena, lo de reposo no entra y lo de cerca sí, pasados unos cuadros;
  - la caché crece con la memoria;
  - en reposo, una carátula que no está en el álbum no toca el original.
- `tests/banco_caratulas_760.c`: `make test` lo pasa con `--comprueba` y falla si una fila nueva vuelve a esperar al disco. Con
  el código del 759 da FALLA.
- `test_mdapp_372`: las carátulas van al álbum (ningún `.smi` nuevo) y en la sesión siguiente se pintan de él.
