# Parche 949: Montaje ya no frena el sistema

<!-- SOMA_949_MONTAJE_AGIL -->

El autor: «ralentizaciones del sistema cuando se usa por ejemplo la aplicación para crear vídeos».

## Medido

Con `escritorio medir`, en QEMU sin aceleración (los tiempos absolutos son mucho peores que en un equipo real; vale la proporción),
con un vídeo 1080p de 11 MB:

| | antes | ahora |
|---|---|---|
| reproduciendo: vueltas del escritorio por segundo | 19 | 93 |
| reproduciendo: trabajo medio por vuelta | 42,8 ms | 3,9 ms |
| reproduciendo: vueltas de más de 50 ms | 53 en 10 s | 3 en 7 s |
| moviendo el cabezal: vueltas por segundo | 61 | 311 |
| moviendo el cabezal: vueltas de más de 50 ms | 85 | 0 |

## Montaje

- **Pinta lo que se mueve.** La ventana entera se dibujaba en cada fotograma. Ahora se guarda una copia con todo lo quieto y encima van
  la imagen y el cabezal. La firma (`firma()`) dice cuándo la copia ya no vale.
- **Un decodificador por vídeo, abierto.** Cada salto y cada miniatura abrían un proceso nuevo y volvían a leer la cabecera. Ahora se
  reutiliza (`vpf_seek`), también para la tira de miniaturas.
- **Miniatura mientras tanto.** El fotograma exacto tarda (hay que decodificar desde el clave anterior). Al mover el cabezal se enseña
  la miniatura más cercana de la tira y se cambia por el fotograma en cuanto llega.
- **Añadir, por detrás.** Leer la duración y la cabecera iba en el hilo de la interfaz: varios cientos de ms sin ratón. Ahora hay un hilo.
- **Miniaturas con prioridad de fondo**, y paradas mientras se reproduce.
- El ratón se atiende siempre; lo que se junta es el pintado (como mucho cada 14 ms).

## El escritorio

- **La barra.** Encima de las ventanas, repintarla es recomponer su franja: fondo, sombras y ventanas que caen ahí. Se hacía en cada
  latido. Con la misma firma (`hz_barra_firma`) solo se recompone el botón de SOMA, por el orbe; escondido, nada.
- **`dock_pisa` justo.** Contaba como tapada por el dock cualquier ventana a menos de 40 puntos a los lados o 72 por encima, y entonces
  el latido lo rehacía todo. Le pasaba a Montaje recién abierto. Ahora cuenta lo que el dock dibuja de verdad.
- **Arrastrar dentro de Montaje** ya no obliga a recomponer el escritorio.

## Pruebas

- `test_montaje_agil_949.py`: `dock_pisa` ejecutada con ventanas al lado, debajo y encima; el resto, que las piezas sigan en su sitio.
- `escritorio zona comprueba` (cada repintado parcial contra uno entero, punto por punto): lo mismo que antes del parche.
