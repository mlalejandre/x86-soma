# Parche 729 — «En pantalla completa»

Marcador: `SOMA_729_PANTALLA_COMPLETA`

El jugador (parche 726) entiende que el juego se quiere en grande:

- «Quiero jugar al Sonic de Mega Drive en pantalla completa»
- «Pon el último juego a toda pantalla»
- «Juega al Tetris de Game Boy en grande»
- y también «maximizado» o «maximizada».

Hace lo de siempre (abrir, volver a donde lo dejaste, ponerte uno al azar) y además maximiza la ventana de Consolas.

## Cómo

- **`jug_entiende`** quita de la frase «pantalla completa», «toda pantalla», «en grande» y «maximizado/a», junto con su «en» o
  «a», y lo apunta en `struct jug_pet` (`grande`). El título se busca sin esas palabras.
- **`gui_maximiza_megadrive()`** (`gui_horizonte.c`) maximiza la ventana de Consolas con la misma función que el botón de
  maximizar de la barra de título (`hz_maximiza`). Lo hace en el turno de la ventana (`gui_turn_begin`), como la orden
  `escritorio ventanas N maximizar`. Si ya estaba maximizada, no la toca.

## Pruebas

- **`test_jugador_726`** (63, +4): las tres frases, y que sin pedirlo no se apunta.
- **`test_mdapp_372`** (304, +2): «en pantalla completa» maximiza; «pon el sonic dos» no.
- **QEMU** (`prueba_consolas_577`, md, 18 de 18): `megadrive pide quiero jugar a qemu de mega drive en pantalla completa` y luego
  `escritorio ventanas` dice «Consolas (0,40 1920x1040) activa maximizada».
