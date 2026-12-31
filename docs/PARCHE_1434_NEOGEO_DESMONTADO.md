# Parche 1434: abrir en el estudio un juego desmontado

<!-- SOMA_1434_NEOGEO_DESMONTADO -->

Va encima del 1433. Los juegos de Neo Geo que desmonta el Deconstructor se abren en «Crear juegos»: se juegan, se miran por dentro y se cambian.

## Cómo se abre

- En el Deconstructor, con el juego ya desmontado: **Abrir en Crear juegos**.
- En la pantalla de inicio del estudio, donde salen con los demás y dicen «desmontado por el Deconstructor».
- En la Terminal: `megadrive neogeo estudio <nombre>`.

La carpeta es la misma, `/usuario/deconstruidos/<juego>`, con un `proyecto.txt` que dice `desmontado: si`.

## Lo que se puede hacer

- **Dibujar en una figura.** En *Por dentro → Vídeo* se pulsa en un personaje y en **Dibujar en esta figura**. Sale en el editor con sus casillas juntas y sus
  colores, y al guardar cada casilla vuelve a su hoja. El juego sigue por donde iba, con el dibujo nuevo. Si traes un dibujo de otro sitio, cada punto se
  queda con el color más parecido de la paleta. En *Casillas* se puede abrir una suelta.
- **Ver las variables.** Salen las direcciones de la memoria que nombra el programa, con lo que valen ahora. Con el ojo, el juego se para en la línea que
  cambia una.
- **Ir paso a paso**, pararse en una línea y ver qué rutinas gastan más.
- **Poner nombres.** Una rutina se renombra cambiando su `L_001234` en todos los sitios. Una variable, con `vidas equ $100234`. Los nombres salen en el depurador.
- **Cambiar el programa.** Los errores dicen el archivo y la línea. Si el programa conserva sus sitios, el cambio entra sin parar la partida.
- **Exportar** el cartucho, con un archivo por chip.

## Montarlo deprisa

El estudio apunta los dibujos que cambian, y los demás salen del cartucho anterior. Con 64 MB de sprites, en la máquina de pruebas, montar entero tarda 6 segundos y
con un dibujo cambiado, 0,22. Al abrir el juego y al exportarlo se monta entero.

## En los demás proyectos

Al pulsar en un personaje en *Vídeo* se elige entero, aunque sus tiras no estén unidas. Antes solo se elegía una.

También arregla que un paso pedido sin estar parado en ninguna línea (desde la pausa, o con `megadrive neogeo depura paso`) no hacía nada: ahora se para en la
siguiente.

## Límites

- Los colores los pone el programa: no se cambian desde el editor de dibujos.
- Las casillas no cambian de sitio ni de número.
- Si se ponen o se quitan instrucciones, lo de detrás se mueve, y lo que iba como dato con una dirección dentro deja de valer. En ese caso, o si el trozo
  se sale de sus 64 KB, hay que buscarle sitio en una zona vacía.
- Del programa solo se leen los dos primeros megas. Los demás bancos van como datos.
- Con más de 14 000 instrucciones, el tiempo se mide por rutinas y no por líneas. El paso a paso va igual.
- El ayudante, las pruebas y las copias son para los proyectos hechos en el estudio, y aquí no salen.

## Pruebas

`tests/test_ng_1434.c` monta un juego de SOMA, lo desmonta y lo abre. Comprueba que sale el mismo, byte a byte; que la figura tiene los mismos puntos que la
pantalla; que al pintar solo cambian sus bytes, y que montado entero da lo mismo que aprovechando el anterior; los nombres, el paso a paso (también como si no
cupieran las instrucciones), los errores y los chips.

`tests/prueba_neogeo_desmontado_1434.py` hace lo mismo en SOMA arrancado en QEMU, con el Deconstructor, el montador y el emulador en sus procesos aparte.

## Sin verificar

Solo se ha probado con juegos hechos en SOMA. Con uno comercial falta por ver que las figuras salgan bien en los que mueven las casillas solos
(autoanimación), y cuánto se tarda en el T480s.
