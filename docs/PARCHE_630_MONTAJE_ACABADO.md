# Parche 630 — Montaje (9): el acabado

<!-- SOMA_630_MONTAJE_ACABADO -->

Noveno parche del editor de vídeo. Trae lo que le faltaba para acabar bien un vídeo: miniaturas de cada momento en la línea de
tiempo, cuatro estilos de título, voz en off y sonido normalizado al exportar. **Necesita `make`.**

## Tira de miniaturas

Cada cuadro de un clip de vídeo en la línea de tiempo muestra **el instante del archivo que le corresponde**. Antes se veía
siempre el primer segundo repetido. Se tienen en cuenta el punto de entrada, la velocidad del clip y el zoom.

- Los instantes se redondean a 1, 2, 5, 10, 30 o 60 s según el zoom. Así se reaprovechan al moverse por la línea de tiempo y no
  se piden cientos.
- Mientras llega la miniatura de un instante, se ve la del principio del archivo.
- La caché pasa de 160 a 256 miniaturas de 160×90 (14 MB como mucho). Cuando se llena, reutiliza la que lleva más tiempo sin
  pedirse, nunca una pedida en los últimos 2 s.
- Se hace primero lo último que se ha pedido, que es lo que está en pantalla.

## Estilos de título

En el diálogo del título (T) hay cuatro botones. En la orden, `montaje titulo <clip> [centro|banda|creditos] <texto>`.

| Estilo | Cómo es |
|---|---|
| Abajo | Centrado abajo, con sombra (como hasta ahora). |
| Centro | Grande, en el centro (portadas). |
| Banda | **Rótulo**: alineado a la izquierda sobre una banda oscura con una raya rosa, en el tercio inferior. Para nombres y cargos. |
| Créditos | Centrado. **Sube de abajo arriba** durante todo el clip, sin fundido. |

**Varias líneas**: en la ventana se separan con `|`; en la orden, con `//`, porque en el shell `|` es una tubería. El texto se
ajusta al ancho y el tamaño sale del lado corto, así que también funciona en vertical. El archivo `.montaje` guarda el estilo
por su nombre (`titulo banda Ana García|Directora`).

## Voz en off

Botón **Voz** en la línea de tiempo, o la tecla **R**.

- La vista previa arranca desde el cabezal y se graba el micrófono (mono, 48 kHz) mientras se habla sobre la imagen. Aparece un
  piloto rojo con el tiempo y el nivel, y en la pista de música se ve crecer lo grabado.
- **R**, **Espacio**, **Parar**, el final del vídeo o cerrar la ventana paran la grabación. Lo grabado se guarda como WAV en
  Mi unidad/Audio (o en `/grabaciones` del almacén) y entra en la pista de música **marcado como voz**, en azul y con un
  micrófono.
- Una voz **baja la música** igual que el sonido de un clip, con las mismas rampas de 300 ms. Ella no se baja.
- Lo que dura menos de 0,3 s no se añade, y se avisa.

Órdenes:

- `montaje voz graba [segundo]` y `montaje voz para` para grabar.
- `montaje voz estado` para ver cómo va.
- `montaje voz [segundo] <archivo>` pone un archivo ya grabado como voz.

En el archivo `.montaje`, la línea `voz` va detrás de su `musica`.

El reproductor aislado (ring 3) ahora lee **WAV** PCM de 16 bits, mono o estéreo y a cualquier frecuencia. Montaje también lo
ofrece en su pestaña Música.

## Normalizar el sonido

En el diálogo de exportar, *Volumen*: **Tal cual** o **Normalizar**. En la orden, `montaje normaliza si|no`. El montaje
automático lo activa.

Al exportar, después de preparar el sonido, una pasada («Ajustando el volumen…») mezcla todo el montaje y mide su valor eficaz y
su pico. `mj_normaliza` calcula la ganancia que lo lleva a **−16 dBFS eficaces**, con estos límites:

- el pico no pasa de −1 dBFS;
- la ganancia queda entre −18 dB y +18 dB.

La ganancia se aplica a cada trama antes del codificador AAC. La vista previa no cambia.

## Pruebas

- `tests/test_montaje_630.c` (anfitrión, con ASan, 55 909 comprobaciones) cubre:
  - nombres y archivo de los estilos, y la ida y vuelta idéntica;
  - el rechazo de un estilo desconocido;
  - los créditos con alfa entera;
  - la voz que baja la música y no se baja a sí misma, con rampa al acabar;
  - `voz` y `normaliza` en el archivo;
  - la ganancia de normalizar: casos exactos, límites y 20 000 casos al azar contra la fórmula.
- `tests/prueba_montaje_630.py` (QEMU, 13/13): tres clips, rótulo en banda, créditos, música, voz WAV, intento de grabar con el
  micrófono y normalizar. Comprueba:
  - el archivo del proyecto;
  - que la música baja 2,1 veces bajo la voz;
  - el volumen eficaz final de −16,0 dBFS;
  - la raya rosa abajo a la izquierda;
  - que los créditos suben (de y≈664 a y≈153);
  - la ventana con su tira de miniaturas.

  En QEMU el micrófono graba silencio sin muestras, así que el editor avisa «demasiado corta». Con micrófono real se añade.

Siguen pasando 623, 624, 626, 627, 628 y 629.
