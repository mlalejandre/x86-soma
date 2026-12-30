# Parche 1411: la ventana para crear juegos de Neo Geo

<!-- SOMA_1411_NEOGEO_ESTUDIO -->

Va encima del 1410. Trae la aplicación «Crear juegos»: el proyecto, los editores y el juego en marcha, en una sola ventana. Cómo se usa está en
`docs/NEOGEO_ESTUDIO.md`.

## Qué trae

- `src/apps/neo_est.c` y sus `neo_est_*.inc`: la ventana. Los datos son los mismos archivos de texto y PNG del proyecto, así que se puede seguir a
  mano y al revés. Cada cambio guarda cómo estaba el archivo, y con eso se deshace todo.
- `src/apps/neo_juego.h`: lo que la ventana pide a la aplicación Consolas. La parte de Consolas está en `md_estudio.inc` (montar, pintar el juego en
  otra ventana, los mandos) y en `md_atras.inc`.
- `md_atras.inc`: apunta los botones de cada cuadro y guarda una partida entera cada segundo. Con eso se vuelve a cualquier cuadro del último minuto
  y se repite lo jugado, con el mismo cartucho o con otro recién montado. Ocupa unos 18 MB mientras se juega desde el estudio.
- Un cartucho recién montado sigue en la misma partida si los nombres del programa están en los mismos sitios. Si no, `salida/prueba.txt` le dice al
  montador en qué nivel y en qué sitio empezar. Al exportar no se hace caso de ese archivo.
- El editor de código colorea NeoScript, ensamblador y los textos de «clave: valor», y pone la sangría tras los dos puntos.
- `megadrive neogeo estudio [nombre]`, el icono en Inicio (en Crear) y el botón Crear de la Juegoteca cuando se mira Neo Geo.

## Pruebas

- `tests/test_ng_1411.c`: la ventana pintada y manejada, con el montador y la consola de verdad: crear, jugar, cambiar la velocidad con la partida en
  marcha, volver atrás, repetir, errores, añadir, copiar, renombrar, quitar, deshacer, exportar, el mando, y 2.500 clics y teclas al azar.
- `tests/test_mdapp_372.c`: volver a un cuadro da la misma memoria que tenía, y repetir acaba igual.
- `tests/prueba_neogeo_estudio_1411.py`: en SOMA arrancado en QEMU, crear un proyecto, abrirlo, jugar con el teclado y mirar la pantalla.

## Sin comprobar

- No se ha probado en el T480s: los cuadros por segundo dentro de la ventana, con el equipo de verdad, están por medir.
- En este parche los niveles, los dibujos y las canciones se ven, y se cambian en su pestaña Texto. Sus editores llegan en los siguientes.
