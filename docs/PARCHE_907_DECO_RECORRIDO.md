# Parche 907 — El Deconstructor usa tus partidas: las fases a las que llegaste

<!-- SOMA_907_DECO_RECORRIDO -->

El autor: el Deconstructor agrupa bien los personajes y saca el sonido, pero **solo de la primera pantalla**, «como si solo captase
unos segundos de juego». Es así: no es un límite de tamaño ni del sistema. El Deconstructor juega él solo 30 segundos con el mando a
ratos y luego explora por ramas desde ahí (unos 3 minutos más); jugando a ciegas no pasa de la primera fase. Los gráficos comprimidos
de otras fases ya salían por las tablas de la ROM (898), pero los personajes, los sprites y el código de cada fase salen de lo que se
ve en pantalla.

## Qué cambia

- **Consolas guarda partidas por el camino** mientras juegas a la Mega Drive: una cada 45 segundos de juego (sin contar la pausa ni
  con la ventana detrás), las 32 últimas, junto a las tuyas (`<juego>.r00` a `.r31`; `.rix` dice cuál toca). El hilo de la partida
  solo copia el estado; lo escribe otro hilo, como la memoria del cartucho (796), para no dar tirones. `megadrive recorrido on|off`.
- **Al deconstruir**, Consolas copia a la carpeta del juego (`partidas/NN.est`) tus partidas: la de «volver donde lo dejaste»
  (ranura 9), las de las ranuras 0 a 8 y las del camino.
- **El Deconstructor juega desde cada una** 15 segundos con el mando a ratos, después de su exploración de siempre, y con lo que ve
  (fotos, sprites, gráficos, código) hace lo mismo que con lo demás: los personajes y los gráficos de esas fases salen en la carpeta.
  El rastreo de origen (896) no va en las partidas: lo que ya traía la partida en la memoria de vídeo cuenta como de origen
  desconocido; lo que carga el juego al seguir jugando, con su origen.
- **`juego.txt`** dice cuántas partidas se usaron, cuántos cuadros se jugaron desde ellas y cuánto código nuevo dieron; sin ninguna,
  explica cómo conseguirlas.

## Cómo usarlo

Juega con normalidad (con Consolas guardando por el camino, o guardando tú en las ranuras) hasta donde quieras, y después
«Deconstruir otra vez» en la ficha del juego (o `megadrive deconstruye <juego>`).

De momento, la Mega Drive (la consola en la que lo pidió el autor). Las demás guardan igual sus partidas en las ranuras; llevar esto
a cada Deconstructor es el mismo trabajo, consola a consola.

## Comprobado

`tests/test_deco_907.c` (11): un cartucho con dos «fases» (con la palabra $FF0000 a 0 lleva a la VRAM cuatro tiles de $8000; a 1,
otros cuatro de $9000). Sin partidas sale solo la primera y `juego.txt` dice «partidas: ninguna»; con una partida guardada en la
segunda (y otra que no es de la Mega Drive, que se salta), salen las dos, `juego.txt` cuenta «partidas: 1, jugadas 900 cuadros» y la
carpeta da la misma ROM. Sin jugar desde las partidas (mutación) fallan 2. `test_mdapp_372` comprueba `megadrive recorrido`.
