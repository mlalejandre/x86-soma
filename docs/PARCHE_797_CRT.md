# Parche 797: el CRT y los modos de imagen, en dos núcleos y sin cálculos repetidos

Marcador: `SOMA_797_CRT`. Tercero de la tanda contra los tirones de Consolas (después del 795 y el 796).

## Qué pasaba

En el T480s, *Donkey Kong Country* con la imagen CRT a 1121×841: el modo de imagen costaba **5,7 ms por cuadro, casi el doble que
emular la consola** (3,0 ms). Las dos cosas se hacían una detrás de otra en el mismo núcleo, y solo se dibujaban 41 cuadros de cada
60.

El CRT calculaba en cada punto, y en cada cuadro, cosas que no dependen del juego: la curvatura del cristal (de qué punto y de qué
fila del juego sale cada punto de la pantalla), el perfil de la línea de barrido y la viñeta de las esquinas.

## Lo que cambia

- **El CRT con su tabla.** Lo que no depende del juego se calcula una vez por tamaño de ventana (`crt_tabla` en `emu_filtro.c`).
  Por cada punto de la salida se guardan la columna y la fila de origen y el peso de la mezcla, en 32 bits (el bit 31 indica que
  cae fuera del cristal), y su brillo en 8 bits. En cada cuadro solo queda mezclar dos puntos y aplicar la máscara RGB. Sale
  **exactamente lo mismo** que antes. Con un juego de más de 512 de ancho o de alto, que no cabe en la tabla, se calcula como antes.
- **El modo de imagen en dos núcleos.** Nítida, Suave, Líneas y CRT solo miran su fila de origen, así que se pueden repartir por
  filas. El proceso de la consola (`emusvc.c`) lanza, junto con el cuadro, un segundo hilo en otro núcleo libre. Ese hilo espera
  (con `pause`) a que el primero haya emulado. Entonces el primero hace la mitad de arriba y el segundo la de abajo, a la vez.
  LCD (por la estela) y Píxel art (Scale2x/3x) necesitan antes una pasada sobre toda la imagen y siguen en uno.
  - Sin un segundo núcleo libre, o si su hilo fallara, todo en uno, como antes.
  - Si el segundo no acabara en 0,1 s, el primero hace también la mitad de abajo.
  - Suave tiene una fila de trabajo por mitad (`fila2`).
  - Mientras se emula, el segundo hilo espera ocupando su núcleo: unos milisegundos por cuadro, solo con un modo de imagen puesto.
- **Se ve que funciona.** El proceso dice en cuántos núcleos se aplicó (`emu_ctl.fil_partes`, `EMU_VERSION` 8):
  - `megadrive imagen` añade «en dos núcleos»;
  - `megadrive medir` añade la línea «modo de imagen en dos núcleos: N de M cuadros».

## Lo que se ha medido

En el anfitrión de desarrollo (Xeon a 2,1 GHz y con la máquina ocupada en las pruebas; el T480s es más rápido), el CRT de un cuadro
de Super Nintendo, compilado como el proceso de la consola:

| | antes | con la tabla | con la tabla, en dos núcleos |
|---|---:|---:|---:|
| 1121×841 | 7,4 ms | 4,9 ms | unos 2,5 ms |
| 1280×960 | 8,4 ms | 5,8 ms | unos 3 ms |

En QEMU con tres núcleos, 107 de 107 cuadros con CRT se repartieron entre dos núcleos, y la imagen sale entera, sin costura en el
medio. En el T480s se espera que el CRT de *Donkey Kong Country* pase de 5,7 ms a menos de 2, y que la consola vuelva a dibujar los
60 cuadros.

## Pruebas

- `tests/test_filtro_695.c` (+7):
  - el CRT con la tabla sale igual punto a punto que el de antes (imágenes al azar, siete tamaños de consola y de ventana, con el
    ancho de fila mayor que la imagen, y en un segundo cuadro);
  - después de Píxel art, que usa la misma memoria, la tabla se rehace bien;
  - con una imagen de 640 de ancho no hay tabla y sale igual;
  - los seis modos repartidos en dos (la mitad de abajo primero) salen igual que de una vez;
  - solo se reparten Nítida, Suave, Líneas y CRT, y no se aceptan tamaños imposibles.
- `tests/test_emu_medida_759.c` (+1): «modo de imagen en dos núcleos» en el informe.
- `prueba_consolas_577` (QEMU, dos núcleos): la Super Nintendo con CRT filtrada en ring 3 y `megadrive medir`.
