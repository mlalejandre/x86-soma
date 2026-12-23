# Parche 1033: desplazarse por una web solo pinta la tira que falta, y la ventana ya no dibuja a medias

<!-- SOMA_1033_COMPOSITOR -->

## Qué pasaba

Desde el 203 la página se pinta más alta que la ventana, y mientras lo que se ve quepa dentro solo hay que correr la imagen. Pero al acercarse al borde se pintaban otra vez dos pantallas enteras, aunque casi todo fuera lo mismo.

Medido en el banco con las webs grabadas, a 1900x960, en milisegundos de procesador:

| Web | Dos pantallas (antes) | Una tira de 160 (ahora) |
|---|---:|---:|
| elmundo.es | 22 (39 la peor) | 2,7 |
| marca.com | 21 (32) | 2,3 |
| elcorteingles.es | 24 (34) | 8,0 |
| aemet.es | 22 (36) | 1,5 |
| bbc.com | 11 (18) | 0,9 |
| rtve.es | 13 (17) | 1,0 |

A 60 imágenes por segundo hay 16 ms para cada una: antes se perdían dos o tres cada poco, y ahora casi nunca. En el T480s no está medido; `navegador medidas` lo dice.

## Cómo va

**Anillo.** La fila `y` del documento se guarda en `(y - base) mod filas`. Bajar pinta la tira de debajo sobre las filas de arriba, que ya no se ven: no hay que mover nada de sitio. Vale igual para el proceso que pinta y para la copia del núcleo.

**Prioridad.** Si falta algo de lo que se ve, se pinta ya. Si solo falta margen, se hace en ratos libres, de cuarto en cuarto de pantalla y más por el lado hacia el que se va. Con la página cambiando sin parar no se llena, porque se tiraría.

**Dos copias.** Una tira va a la copia que se está viendo, a filas ocultas. Si todo es nuevo va a la otra y se cambia de golpe. La ventana lee la cabecera con un número de versión, así que nunca mezcla medidas de una con puntos de otra.

**Capas.** Los elementos fijos siguen aparte (525). Lo pintado lleva escrito entre qué desplazamientos vale, y cada tira lo puede estrechar.

## Comprobado

- `test_anillo_1033.c`: 120.000 pasos al azar; la vista siempre entera, cada fila en su sitio y ninguna tira encima de lo que se ve.
- `test_motor_web_959.py` (1033): siete páginas de prueba pintadas de una vez y a tiras de 1 a 256 filas, iguales punto por punto. En las diez webs grabadas cambia como mucho un nivel de gris en alguna esquina redondeada, y solo con tiras de una o siete filas, que en el sistema no se dan.
- `prueba_compositor_1033.py`, en QEMU: diez paradas en una página larga, con y sin cabecera fija y títulos pegajosos; lo pintado a tiras y un repintado completo son idénticos. Los dos fallos de los pegajosos salieron aquí.

## Límites

- Una página con un aviso que tapa más de media ventana se sigue pintando entera a cada paso, como antes.
- Si la cabecera fija es translúcida, lo que se adivina debajo se actualiza al parar, no mientras se mueve.
