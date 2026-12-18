# Parche 887 — El Deconstructor saca toda la música (Mega Drive): una prueba de sonido automática

<!-- SOMA_887_DECO_MUSICA -->

El autor deconstruyó Sonic (Mega Drive) y solo salió parte de la música del principio, algo de los fondos y algunos sprites. Tenía
razón en el diagnóstico: el Deconstructor solo saca de la ROM, sin jugar, el **código** y los **gráficos sin comprimir**. Todo lo
demás sale de lo que se ve o se oye mientras juega solo (30 s y luego hasta 3 minutos explorando con pulsaciones al azar). La música
se grababa solo en los primeros 30 s (`musica/escena_*`).

Es el primero de una serie, en este orden:

1. **toda la música**, consola a consola (este parche: Mega Drive);
2. **todos los gráficos**, también los comprimidos (Nemesis, Kosinski… en Mega Drive);
3. **fondos y niveles**: mapas comprimidos con formatos conocidos y explorar mejor.

## La prueba de sonido

1. **El buzón del sonido.** Mientras se juegan los 30 s, el núcleo avisa de cada escritura en la RAM del 68000 y en la del Z80
   (`deco_esc`, nuevo en `md_core`), con el contador de programa de quien escribe.
   - Una dirección es candidata si:
     - una rutina deja en ella un número distinto de 0;
     - y como mucho 4 cuadros después **otra** rutina la pone a 0 al recogerlo.

     Así funcionan SMPS (el de Sonic) y la mayoría de controladores.
   - Se descartan las que cambian sin parar (más de 200 escrituras) o en las que casi nada se recoge.
   - Mientras se juega, se guarda una partida cada segundo.
2. **El momento S:** el cuadro justo antes de la primera petición. El controlador ya está listo y suele estar en silencio. Se llega
   con la partida guardada más cercana y el mismo mando.
3. **Se comprueba el buzón por su efecto.** Una candidata vale si, al dejar en ella el número que el juego dejó, el controlador lo
   recoge y suena distinto que sin pedir nada.
4. **Para cada número de 1 a 255**, desde S, se deja en el buzón y se oyen 3 s.
   - Mientras tanto el juego no puede pedir nada **por ninguna candidata**. En Sonic la cola tiene varios huecos: el «SEGA» va por
     uno y la música de la portada por otro, unos segundos después; sin esto taparía la canción que se graba.
   - Si el controlador lo recoge y suena distinto que sin pedir nada, es una canción o un efecto.
   - Si suena exactamente igual que otro número, es el mismo (un alias) y no se repite.
5. **Cada una se graba entera**: hasta 60 s, o hasta 3 s de silencio.
   - `musica/prueba_XX.vgm`: XX es el número con que se pide. Empieza con el estado de los chips en S (instrumentos y ajustes
     puestos antes) y se oye en cualquier reproductor de VGM.
   - `musica/prueba_XX.wav`: una muestra de 15 s, mono, 22050 Hz (la carpeta se arma en memoria).
   - `musica/prueba_de_sonido.txt`: el buzón y, de cada número, su duración y si es canción o efecto (menos de 6 s).
   - Todo junto cabe en 72 MB como mucho; si no, se dice.

La prueba se hace una vez aunque la comprobación de ida y vuelta pida rehacer la carpeta. La música de los 30 s sigue saliendo como
antes, y la carpeta sigue dando la ROM idéntica.

`juego.txt` dice cuántas canciones y efectos salieron; `LEEME.txt` lo explica. En la Terminal, `megadrive deconstructor` cuenta
las «piezas de música»: las escenas de los 30 s y lo de la prueba de sonido.

## Límites

- **Si el juego no pide la música por un buzón así**, no se encuentra y `juego.txt` lo dice: solo queda la música de los 30 s.
  Puede llamar al controlador directamente, o usar un buzón que no se vacía.
- **Lo que el controlador hace solo con varios números seguidos** (secuencias de órdenes) no sale.
- **Canciones de más de 60 s:** se cortan a los 60 s, lo que basta para oír su bucle en casi todas.

## Pruebas

**`tests/test_deco_887.c`** (en `make test`). El cartucho de prueba tiene un controlador al estilo SMPS:

- una cola de dos huecos, `$FFF00A` y `$FFF00B`;
- tres canciones en el PSG ($81, $82 y $83, la última de 7 s);
- dos efectos ($A0 y $A1);
- un alias ($90 = $81).

En los 30 s el juego pide $A1 por `$FFF00B`, luego $81 por `$FFF00A`, a los 5 s cambia a $82 y luego pide $A0. Se comprueba que:

- encuentra el buzón (`$FFF00B`, el de la primera petición) y saca las cinco, cada una con su VGM (con sus notas) y su WAV (con
  sonido);
- el alias no sale aparte y se cuenta;
- en la grabación de $81 **no se cuela $82**. Sin bloquear los demás huecos, sí se cuela: la prueba falla, comprobado;
- la música de los 30 s sigue estando y la carpeta vuelve a dar la ROM.

`test_deco_734` y `test_deco_776` (los de antes de la Mega Drive): bien.

**En QEMU, con el pendrive de SOMA** y el mismo cartucho, en el proceso aislado `decosvc`: el mismo resultado (buzón `$FFF00B`,
3 canciones, 2 efectos, 1 alias) y «ida y vuelta comprobada». Sin pendrive la carpeta va a `/tmp`, en el sistema de archivos en
memoria (256 archivos para todo el sistema), y con todos los WAV no cabe: ahí se dice «No se pudo escribir…». Con el pendrive no
hay ese límite. Por eso, sin buzón no se añade ningún archivo (lo dice `juego.txt`).

**Con Sonic**, el autor dirá lo que sale. Con su controlador (SMPS para el 68000) debería encontrar la cola y sacar todas las
músicas y efectos.
