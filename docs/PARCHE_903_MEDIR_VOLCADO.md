# Parche 903 — Medir el volcado de los juegos: desgarros, tirones y escalado

<!-- SOMA_903_MEDIR_VOLCADO -->

Primero de la serie de fluidez de los emuladores. El autor ve dos cosas: **saltos frecuentes** cuanto más grande es la ventana (y a
pantalla completa), y en los scrolls laterales, sobre todo desde las 16 bits, **franjas ligeramente desfasadas** (un desgarro muy leve
o un avance que no es continuo). El 885 ya intentó arreglar el desgarro y no bastó.

Antes de tocar nada hay que saber **cuál de las cuatro causas** que se sospechan pesa de verdad en el ThinkPad. Este parche no cambia
cómo se ve ni cómo se mueve nada: solo añade medidas a `megadrive medir`.

## Qué se sospecha (y qué medida lo confirma o lo descarta)

| Causa | Qué cuenta ahora `megadrive medir` |
|---|---|
| La consola va a su ritmo (59,92 Hz, 60,10 Hz…) y el panel al suyo: se repiten y se pierden cuadros | Cuadros nuevos del juego según cuántos retrazados del panel pasan entre uno y el siguiente: 1 es lo ideal, 0 es un cuadro perdido (dos en el mismo retrazado), 2 o más es un cuadro repetido |
| Desde 1280x960 la imagen se escala dos veces (el filtro llega a 1280x960 y luego se estira a la ventana): filas y columnas dobladas | Tamaño de la imagen en la ventana, tamaño del filtro y si el segundo escalado es entero |
| La copia a la memoria de vídeo se deja alcanzar por el barrido de la pantalla | Cada copia: línea del barrido al empezar, cuánto tarda, margen que le sobra antes de que el barrido llegue a su borde de abajo, y cuántas veces no sobró (desgarro posible) |
| Cuanto mayor la ventana, más trabajo por cuadro en el escritorio | Cuánto cuesta pintar la imagen en la ventana y cuánto tarda cada copia, junto al tamaño |

Además: el tamaño real de la pantalla (y del escritorio si Ajustes lo estira) y la frecuencia real del panel, calibrada con el barrido de
la gráfica Intel.

## Cómo se mide

- **`barrido.c`**: `barrido_copia_empieza` / `barrido_copia_acaba` rodean cada copia de la zona del juego; `barrido_cuadro_visto` se
  llama si esa copia llevaba un cuadro nuevo. Todo con el contador del procesador y la línea que barre la pantalla (PIPEDSL).
- **Desgarro posible.** Con la copia de arriba abajo a paso parejo y el barrido en la línea `s` al empezar:
  - `s` dentro de la zona copiada: las filas de arriba salen con lo viejo y las de abajo con lo nuevo, desgarro seguro;
  - `s` fuera: la copia va por delante mientras la copia dure menos que lo que tarda el barrido en llegar a la fila de abajo de la
    zona. La diferencia es el **margen**; si es negativa, el barrido alcanza a la copia.
  Es un modelo: si un núcleo tarda en despertar, la duración total lo incluye y el margen sale corto.
- **Retrazados.** Entre dos cuadros nuevos del juego, la diferencia de líneas del barrido dice qué parte de un cuadro pasó y el tiempo
  que sobra dice cuántos cuadros enteros. Una pausa de más de medio segundo no cuenta como tirón.
- **`fb.c`**: `fb_barrido_antes` deja la zona; la copia se mide justo después de esperar al barrido y se cierra al acabar (en la
  ruta normal y en la escalada por Ajustes). `fb_juego_cuadro()` lo llama Consolas al pintar un cuadro nuevo.
- **`md_app.c`**: mide el coste de pintar la imagen en la ventana (las dos rutas, la completa y la rápida) y reúne todo en el informe.
- **`emu_medida.c`**: el informe y las **pistas** (hipótesis, no veredicto): si más del 2 % de las copias se dejan alcanzar, si el
  segundo escalado no es entero, si más del 2 % de los cuadros no caen a un retrazado.

Sin gráfica Intel (o con `soma.barrido=off`, o en QEMU) el informe lo dice y da solo el tamaño y el coste de pintar. Nada de esto
cambia la salida a pantalla: con `megadrive medir` apagado solo se paga una lectura del contador por copia (y dos del barrido).

## Cómo usarlo en el portátil

1. Abrir un juego de 16 bits con scroll lateral (Sonic, por ejemplo), con la ventana de Consolas delante.
2. `megadrive medir`; jugar un minuto moviéndose de lado; `megadrive medir` otra vez. El informe sale por pantalla y se guarda en
   `/usuario/medida_consolas.txt`.
3. Repetirlo a pantalla completa y con la ventana pequeña.

## Comprobado

`tests/test_medida_903.c` (35 comprobaciones), con el panel simulado de `test_barrido_885` pero con **reloj virtual**, así que no
depende de la carga del anfitrión: copias con el barrido en el borde de abajo (margen de ~13 ms, sin desgarro), con el barrido dentro de
la zona (desgarro seguro), por encima con copia rápida y lenta, por debajo con copias de 12 y 17 ms; cuadros cada dos retrazados,
dos cuadros en uno, la vuelta de la línea, una pausa larga, volcados sin cuadro nuevo, zona vacía; y el texto del informe con y sin
barrido, con escala entera y no entera. `test_barrido_885` y `test_emu_medida_759` siguen bien.
