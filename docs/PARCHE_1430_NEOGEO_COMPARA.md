# Parche 1430: comparar dos versiones del juego

<!-- SOMA_1430_NEOGEO_COMPARA -->

Va encima del 1429. Al tocar el motor, una caja o una velocidad, la pregunta es siempre la misma: ¿he cambiado algo que no quería?

En «El juego», pestaña **Pruebas**, hay ahora dos vistas. En **Comparar versiones**:

1. «Fijar esta versión» monta el juego y lo guarda aparte.
2. Se cambia lo que haga falta.
3. «Comparar» juega las partidas de `pruebas:` en las dos versiones a la vez, cuadro a cuadro, con los mismos botones.

De cada partida dice si sale exactamente igual, si se juega igual pero se ve distinta (y en qué parte de los cuadros), o en qué cuadro se separan. En ese
caso enseña las dos pantallas y dónde estaba el jugador en cada una. Al lado, lo que dura, los puntos, los cuadros lentos y el procesador que gasta cada
versión, de media y como máximo.

## Por dentro

- `neo_prue.c`: `arranca()`, `suelta()` y `lee_partida()` salen de lo que ya había; `fija()`, `compara()` y `compara_una()` son nuevas. Son dos Neo Geo a la
  vez, en el mismo proceso aislado que ya usaba el explorador.
- Se piden por `salida/prueba_que.txt`, con `fija` o `compara`. No hay operaciones nuevas en el puente con el proceso.
- Quedan en `salida/`: `referencia.neo`, `referencia.txt` (los niveles y los símbolos de esa versión), `compara.txt` y las fotos.

## Límites

- Solo vale para los juegos con `juego_completo()`, como el explorador.
- La versión fijada ocupa en el disco lo mismo que el juego.
- Si el nivel de una partida no estaba en la versión fijada, lo dice y no la compara.

## Pruebas

`tests/test_ng_1430.c`: sin cambiar nada, igual; con el héroe de otro color, mismo camino y distinta imagen; con más velocidad, el cuadro en que se
separan; fijar otra vez; un nivel que la versión fijada no tenía; y un nivel mal escrito.

## Sin verificar

No está probado con un juego grande (de cientos de megas): hacen falta los dos cartuchos en memoria.
