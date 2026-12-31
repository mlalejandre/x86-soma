# Crear juegos de Neo Geo: el estudio

Se abre desde Inicio («Crear juegos»), con el botón **Crear** de la Juegoteca cuando se mira Neo Geo, o en la Terminal con
`megadrive neogeo estudio Mi Juego`.

## Empezar

Ponle un nombre, elige con qué empieza y pulsa **Crear y abrir**. Plataformas y Naves son juegos enteros que se cambian sin programar. Vacío trae
un muñeco que se mueve, para hacerlo todo en NeoScript. Ensamblador no lleva motor.

## La ventana

- **A la izquierda**, lo que lleva el juego. El **+** de cada apartado añade algo.
- **En medio**, el editor de lo elegido. Arriba están sus pestañas y los botones para cambiarle el nombre, copiarlo o quitarlo.
- **Abajo**, sus números, en barras. Pulsa en la cifra para escribirla.
- **A la derecha**, el juego en marcha.

Hay tres vistas: **Sencilla** (solo lo que hace falta), **Completa** (también los dibujos, el código y lo que gasta de la consola) y **Experta**
(también el motor, el ensamblador que sale de tu código y el procesador por dentro).

## Jugar y cambiar a la vez

**Jugar** (F9) monta el juego y lo empieza. **Este nivel** (F10) empieza por el que estás mirando. Mientras se juega, las teclas y el mando son del
juego; Esc lo para y vuelve a los editores.

Lo que cambies se guarda solo y pasa a la partida en marcha:

- Si solo cambian números (velocidad, salto, vida, colores...), la partida sigue exactamente donde estaba.
- Si cambian las medidas de algo (un nivel más largo, un personaje nuevo), el nivel empieza otra vez, contigo en el mismo sitio.
- Si cambia el código, la partida sigue con el de antes y la barra de arriba avisa: pulsa Jugar para verlo.

## Los niveles

Abajo está la hoja con las casillas del suelo. Elige una, o arrastra para coger varias, y pinta en el mapa.

| Tecla | Herramienta |
|---|---|
| D | pintar delante de los personajes, o volver al suelo |
| B | pincel |
| E | goma |
| G | rellenar |
| R | rectángulo |
| V | cosas: colocar, arrastrar y quitar (Supr) personajes |
| H | mover la vista |
| P | jugar desde donde pulses |
| Z | zonas: sitios en los que pasa algo |

El botón derecho coge la casilla que hay debajo. La rueda mueve el mapa, con Mayús de arriba abajo y con Ctrl lo acerca. A la derecha de la hoja se
dice qué es cada casilla: aire, sólida, tablón (solo se pisa desde arriba), pincho o una rampa.

<!-- SOMA_1438_NEOGEO_CAPAS -->
**Rampas**: son los seis triángulos naranjas. Los dos primeros suben o bajan una casilla entera; los otros cuatro son para las suaves, que ocupan dos casillas.
Si coges las dos mitades a la vez, basta con pulsar la primera. Se dibuja la casilla con la misma forma, se rellena por debajo con casillas sólidas y detrás de lo
más alto va suelo sólido. Los personajes suben y bajan solos, se puede saltar desde ellas, y las balas se paran. El ojo de arriba las enseña.

**Delante** (D) es otra capa de casillas que tapa a los personajes: hierba alta, columnas, ramas. No se chocan con ella. Mientras se pinta, lo demás se apaga.
Gasta 21 tiras, pero solo en las filas en las que hay algo: la raya de abajo ya lo cuenta.

**Zonas**: con Z, arrastra en el mapa para marcar un sitio y elige qué pasa cuando el jugador entra en él: se cuenta una escena, cambia la música,
suena algo, aparece alguien (un jefe, un premio), la cámara se queda quieta, se va a otro nivel o a otro sitio, hay un punto de control, le hace daño
o lo mata. Pueden pasar varias cosas en la misma zona, una vez o cada vez que se entra. La zona se mueve arrastrándola y se estira por la esquina.
En las vistas Completa y Experta también puede avisar a tu código.

La raya de debajo del mapa es el nivel entero. Si algún sitio sale en rojo, ahí hay demasiadas cosas en la misma línea y la consola dejaría de pintar
algunas: sepáralas.

## Los dibujos

En un personaje, la pestaña **Dibujo** enseña un cuadro cada vez, y abajo están todos. En una hoja de casillas o un fondo se ve la imagen entera.

| Tecla | Herramienta |
|---|---|
| B | lápiz |
| E | goma |
| G | rellenar |
| I | coger un color (también con el botón derecho) |
| L | línea |
| R | rectángulo (relleno con Mayús) |
| M | elegir un trozo: arrástralo para moverlo, con Mayús para copiarlo |
| H | mover la vista |

La consola pinta 15 colores en cada casilla de 16x16. Un personaje con más de 15 usa varias paletas, una por casilla, y el editor dice
cuántas. «Dejar 15» junta los parecidos para que le baste una.

## Las animaciones

En la pestaña **Animaciones**, elige cuál arriba y pulsa abajo en los dibujos, en el orden en que salen. En la línea de en medio, arrastra un paso para
cambiarlo de sitio o su borde derecho para que dure más. Los números son cuadros: 60 son un segundo.

Con el altavoz, el paso elegido suena al salir: una pisada, un aleteo. Un paso con sonido lleva un altavoz pequeño.  <!-- SOMA_1442_NEOGEO_PISADAS -->

La caja verde es el cuerpo, con lo que choca. La roja es donde pega o por donde salen las balas. Arrástralas, y estíralas por la esquina.

Con **Solo este dibujo**, las cajas que muevas valen para el dibujo que se ve y no para los demás: así un puñetazo pega solo cuando el brazo
está estirado, y a quien se agacha no le dan en la cabeza. «Sin golpe» hace que en ese dibujo no pegue, y «Como los demás» le quita sus cajas.
Con «Solo este dibujo» puesto, pulsar un dibujo de la tira de abajo lo enseña, sin añadirlo a la animación: así se llega a las cajas de cualquiera. Los
que tienen cajas suyas llevan una marca.

### Más pequeño, creciendo o latiendo

Un personaje puede salir más pequeño de como está dibujado, crecer al aparecer, latir y encogerse al morir. Se elige en su ficha, y el recuadro «En el juego» lo
enseña en marcha. No se puede agrandar: dibújalo al tamaño más grande que vaya a tener.

## Los golpes de un luchador

<!-- SOMA_1437_NEOGEO_GOLPES -->

En un personaje que hace de **luchador** hay una pestaña más, **Golpes**. Arriba está la lista: con **+** se añade uno, y los botones de al lado lo copian, le
cambian el nombre o lo quitan. En el elegido:

- **Los dibujos**, como en una animación: se añaden pulsando abajo, y se estiran y se mueven en la línea de en medio. Los que pegan llevan una raya roja, y el
  que lanza algo, una azul.
- **Las cajas**: las que muevas aquí son del dibujo que se ve. Un dibujo sin caja roja no pega; con «+ Golpe» se le pone.
- **Los cuadros**: dice en cuál pega, cuánto dura y lo que tarda en recogerse. Y quién queda libre antes: con «Si da, +2», tú, dos cuadros antes que él; con
  «Si se cubre, -4», él, cuatro antes que tú. Si sale en amarillo es que ni cubriéndose se libra.
- **Con qué se hace**: el botón (o dos a la vez), las direcciones de antes, y si es de pie, agachado o en el aire.
- **Lo que hace**: daño, empuje, lo que aturde, si tumba, cómo hay que cubrirse, lo que avanza o sube, lo que lanza y la fuerza que gasta.
- **Si da, sigue con**: los golpes con los que se encadena. Con dos golpes del mismo botón, uno que sigue a otro, sale una serie: A, A, A.

**Entrenar** juega con ese luchador contra uno que no se defiende, con la fuerza siempre llena. Lo que cambies se monta y vuelve allí. Start los coloca otra vez.

Para otro luchador, copia uno de los que hay y cambia sus dibujos: sale solo al elegir. Caben ocho. Los escenarios son los niveles del juego, y contra la
máquina se pasa de uno a otro.

## La música

Una canción es una tabla: cada columna es un canal y cada fila, un instante. Todo suena en el chip de la consola, no en una imitación.

- **Tocar** la oye entera y **Desde aquí**, desde el trozo elegido. Mientras suena se pueden cambiar notas, instrumentos y volúmenes: sigue por donde iba.
- Para escribir, pulsa una casilla y toca el piano o las letras (Z S X D C… una octava, Q 2 W 3 E… la siguiente). `1` calla la nota, Supr la borra,
  `+` y `-` le cambian el volumen y `<` y `>` la bajan y la suben medio tono. Con Mayús y las flechas se elige un trozo para copiarlo y pegarlo.
- En lo alto de cada canal, el instrumento, el volumen, por qué lado suena y **M**, que lo calla mientras pruebas (en el juego suena igual).
- **Orden** es la lista de trozos. «Copia» hace otro igual para cambiarle algo; «Nuevo», uno en blanco.
- Caben 4 canales FM, 3 sencillos y 6 voces a la vez, que son todos los que tiene la consola para esto.

## Los efectos

- Pulsa en uno para oírlo. **Sorpréndeme** hace uno al azar de cada clase: salto, moneda, disparo, explosión, golpe o premio. Pulsa hasta que salga uno que te guste.
- Las notas se arrastran para subirlas o bajarlas, y por el borde derecho, para que duren más. «Desliza la nota» la hace subir o bajar mientras suena.
- Cambiar el nombre de un efecto lo cambia también en los personajes que lo usan.

## Los instrumentos

- **FM**: cuatro osciladores que se modulan unos a otros. Elige uno, mueve sus barras y toca el piano a la vez.
- **Sencillos**: tono o ruido, con el volumen dibujado a mano, paso a paso.
- **Voces**: grabaciones. «Traer un WAV…» acepta los de tus carpetas; SOMA los pasa a la velocidad y el formato de la consola.

## La historia

Las escenas se añaden con el + de «Historia y textos». La primera que hagas sale al empezar la partida.

- Una escena son páginas. En cada una eliges la imagen, quién habla y el texto. Se ve como saldrá en la consola, con sus letras.
- **Verla en el juego** la enseña con su música y el texto escribiéndose. Si la cambias, sale lo nuevo.
- Una escena puede ir antes de un nivel («Antes de empezar»), al final del juego o en boca de un personaje: ponle «decorado» y elige qué **Dice**.

## Los textos y los idiomas

En «Textos e idiomas» se elige en qué idiomas va el juego. Los textos del motor ya vienen traducidos y se pueden cambiar; los que falten se
marcan. Los tuyos, con «Un texto tuyo», se usan en el código como `texto(TX_NOMBRE)`.

## Cómo es la partida

En «El juego»: uno o dos jugadores, vidas, cuántas veces se puede continuar, desde dónde se sigue al perder una vida, el menú, la imagen del
título y las escenas del principio y del final.

## El marcador

<!-- SOMA_1443_NEOGEO_MARCADOR -->

En «El juego», pestaña **Marcador**, se ve la pantalla de la consola con los puntos, las vidas, la energía, las llaves y la barra del jefe. Arrastra cada cosa a su sitio,
o muévela con las flechas. Al arrastrar, el recuadro marca lo que se ve seguro en una tele de tubo.

- **Sale / No sale**, el color, las cifras y el dibujo que va delante.
- La energía y la del jefe pueden ir en dibujos, en una barra o en cifras.
- **Número 1** y **Número 2** son tuyos: un cronómetro, unas monedas. En el código, `marcas[0] = 5` y `marcas[1] = 5`.
- Con dos jugadores, lo del segundo sale en azul y se arrastra aparte.
- **Como al principio** lo deja todo como viene.

Los dibujos son letras de `motor/letras.png`, así que se pueden cambiar en el editor de dibujos. En los juegos de lucha el marcador es otro y no se cambia desde aquí.

## Traer música de un MIDI

En una canción, el botón **MIDI** trae un archivo `.mid` y lo deja como otra canción del juego, para tocarla y cambiarla como las demás. (La Partitura de
SOMA guarda en MIDI.)

- Busca la rejilla en la que caen las notas: semicorcheas, tresillos...
- Cada instrumento del MIDI va al que más se le parece de los tuyos, y la batería, a tus voces (bombo, caja, plato, estallido).
- La consola tiene siete voces para las notas. Si suenan más a la vez, se quedan la melodía, el bajo y las más fuertes, y te dice cuántas no cabían.
- El ritmo puede llevar decimales: 120 negras por minuto son 7,5 pasos por semicorchea. Si el MIDI cambia de ritmo, se pone el medio.
- Una canción ocupa como mucho 16 KB. Si no cabe, se corta y lo dice.

## Una música o una voz ya grabada

<!-- SOMA_1441_NEOGEO_GRABA -->

Además de las canciones hechas con notas, la consola puede tocar una grabación entera, como en un disco. En una canción, el botón **WAV** trae un archivo `.wav` y lo
deja como otra canción del juego. Se ve su forma, lo que dura y lo que va a ocupar en el cartucho.

- **Calidad**: cuántas muestras por segundo. 22050 va bien para una música y 16000 para una voz. Con el doble, ocupa el doble.
- **Se repite al acabar**: vuelve al principio.
- Vale cualquier WAV sin comprimir de 8 o 16 bits. Se guarda en el proyecto con un solo canal, que es lo que toca la consola.
- En los 16 MB que hay para las voces caben unos 25 minutos a 22050.

En los **efectos**, la clase **Larga** es lo mismo para una frase o una fanfarria: pide el WAV y listo.

Solo puede sonar una grabación a la vez: si un efecto largo suena encima de una música grabada, la música se calla y, al acabar el efecto, vuelve desde el principio. Los demás efectos y las canciones de
notas suenan a la vez que ella sin problema. Si quieres frases largas durante la partida, usa ahí una canción con notas.

## Que SOMA lo juegue solo

En «El juego», pestaña **Pruebas**, SOMA juega cada nivel a toda velocidad, miles de veces, hasta que lo pasa o se le acaba el tiempo.

- En verde, los niveles que se pueden pasar, y en cuánto. **Ver** enseña esa partida en el juego.
- En rojo, los que no ha conseguido. El dibujo de abajo marca por dónde ha andado y dónde lo matan: si todo acaba en el mismo foso, es que no
  se puede saltar. También puede ser que el nivel sea difícil: prueba «A fondo».
- Dice si algún cuadro no ha dado tiempo a hacerse.
- **Demo** pone esa partida en el título, para cuando no juega nadie, como en las recreativas.
- **Guardar lo jugado** guarda tu propia partida desde que empezó el nivel. Cada vez que pruebes, se repite: si cambias algo y ya no se puede pasar
  igual, te lo dice.

Sabe jugar a los juegos hechos con `juego_completo()`. No encuentra los fallos que se ven: eso hay que mirarlo.

### Comparar dos versiones

En la misma pestaña, **Comparar versiones**. «Fijar esta versión» guarda el juego como está. Cambia lo que quieras y pulsa **Comparar**: SOMA juega las
partidas guardadas en las dos versiones a la vez, cuadro a cuadro, y de cada una dice:

- **Exactamente igual** (verde): la misma imagen en todos los cuadros.
- **Se juega igual, se ve distinta** (amarillo): el jugador hace el mismo camino.
- **Se separan** (rojo): en qué cuadro el jugador deja de estar en el mismo sitio, y las dos pantallas de ese cuadro.

También dice cuánto procesador gasta cada versión, de media y como máximo. La versión fijada va en `salida/referencia.neo` y ocupa lo que el juego.

## El ayudante

El botón de la estrella, arriba, abre el ayudante. Usa la IA que tengas puesta en Ajustes; si no lo abres, no se usa ninguna.

- **Una cosa**: le pides un cambio con tus palabras («que el baboso vaya más deprisa»). Te enseña lo que cambiaría, línea a línea, y no toca nada hasta que
  pulses **Adelante**.
- **Un trabajo**: algo más largo («hazme un nivel de nieve y que se pueda pasar»). Va por pasos: cambia, monta, mira los errores, juega el nivel solo y corrige.
  Puedes pedir que te pregunte antes de cada paso, y pararlo cuando quieras.
- **Deshacer lo de la IA** quita de una vez todo lo de la última petición.
- Si algo no se monta, **Que lo arregle la IA** le cuenta el error.

Solo puede tocar los archivos del juego: ni el motor ni nada de fuera del proyecto. Se equivoca a veces; por eso te lo enseña y lo prueba.

## Buscar en el código

<!-- SOMA_1439_NEOGEO_BUSCA -->

Debajo del texto hay una barra. Lo que hace también está en el botón derecho, encima de una palabra:

| Botón | Tecla | Qué hace |
|---|---|---|
| Buscar en todo | Ctrl+Mayús+F | En el código, los personajes, los niveles, las canciones y los textos. Los resultados salen abajo: pulsa en uno para ir |
| Ir a donde se hace | F12 | La función, la variable, el campo o la constante del cursor, también si es del motor. En `P_HEROE` abre la ficha del héroe |
| Dónde se usa | Mayús+F12 | Todos los sitios en los que sale |
| Cambiar el nombre | F2 | En todo el programa de una vez. Se deshace de una vez |
| Volver | Alt+izquierda | A donde estabas antes de saltar |

Cambiar el nombre distingue lo que es: si dos estructuras tienen un campo `vida`, solo cambia el de la que has elegido, y una variable de dentro de una función no
toca a la de fuera. No deja poner un nombre que ya exista. Si de algún sitio no se sabe a qué estructura pertenece, lo dice y no lo toca.

Con **Cambiarlo por…**, en la lista de una búsqueda, se cambia ese texto en todos los archivos, sin mirar qué es.

En un juego desmontado sirve para poner nombre a las rutinas: en `L_00A3F2`, F2, y cambia en todo el programa.

## Sugerencias al escribir

<!-- SOMA_1440_NEOGEO_SUGIERE -->

Al escribir dos letras de un nombre sale una lista con lo que puede ser: lo de tu función, lo de tu juego, las funciones del motor, los nombres de los datos (`P_HEROE`,
`S_SALTO`, `M_CAMPO`) y lo del lenguaje. Al lado, cómo se llama y qué hace. **Tab** pone lo que está elegido; con las flechas se elige otro, y entonces también vale Intro.
**Esc** la quita, y **Ctrl+espacio** la saca cuando quieras.

Detrás de un punto salen los campos de esa estructura, y las funciones que empiezan por una como ella (`b.mueve(3)` es `mueve(b, 3)`). Dentro de los paréntesis de una
función se ve lo que va en cada sitio, con el que toca en amarillo.

En el botón derecho, **Qué es** lo explica en un cuadro. Lo que dice sale de los comentarios del programa: escribe uno encima de tu función, o en su misma línea, y saldrá
también.

## Volver atrás en el tiempo

La barra de debajo del juego guarda el último minuto. Arrástrala para volver a un momento, y desde ahí:

- **F6** sigue jugando desde ese punto.
- **F7** avanza un cuadro y para.
- **F8** repite lo que habías jugado, con los cambios que hayas hecho. Sirve para ajustar un salto: juega, cambia la fuerza y míralo otra vez.

**F11** pone el juego en grande.

## Por dentro

En **El juego**, la pestaña **Por dentro** (vistas Completa y Experta) enseña, mientras juegas:

- **En qué se va el tiempo**: lo que tarda cada función del programa en cada cuadro, de la que más a la que menos. «3×» es que se llama tres veces por cuadro.
  Si el total pasa del 90 %, el juego empezará a ir a saltos. Pulsa en una para ir a su código.
- **Las variables**: lo que vale cada una ahora. Las que llevan una flecha se abren (el jugador, los puntos de cada uno). Pulsa en una para cambiarla en la
  partida: quinientas vidas, o el jugador en otro sitio.

En la vista Experta, debajo del código sale lo que cuesta la línea en la que estás, y **Pararse aquí**: cuando el juego pase por esa línea se para, se abre el
código en su sitio y las variables son las de ese momento. **F6** sigue, hasta la próxima vez que pase.

Una vez parado, debajo del código salen los botones para ir despacio:

| Botón | Tecla | Qué hace |
|---|---|---|
| Seguir | F6 | hasta la próxima parada, aunque sea en el mismo cuadro |
| Línea | F7 | la línea siguiente, sin entrar en las funciones que llame |
| Entrar | Mayús+F7 | la línea siguiente, entrando en la función |
| Salir | | hasta que acabe esta función |
| Instrucción | Ctrl+F7 | una sola instrucción del procesador |

En **Por dentro** salen entonces los registros del procesador y la instrucción en la que está. Con el juego en pausa y sin parada, «Línea» lleva a la
primera línea del cuadro siguiente.

**Vigilar una variable**: en la lista de variables, el ojo de la derecha. El juego se para en cuanto cambia, dice lo que valía y lo que vale, y abre la línea
que la ha cambiado. Sirve para lo que más cuesta encontrar: quién me está tocando esto.

**Vídeo** (arriba a la derecha) enseña lo que la consola tiene puesto en la pantalla:

- **Sprites**: las tiras que hay puestas, con su sitio, su alto, su casilla y su paleta. Pulsa en una, o en la imagen, para verla sola.
- **Paletas**: las 256, con sus 16 colores.
- **Capa fija**: las letras del marcador y de los textos.
- **Casillas**: los gráficos del cartucho, con la paleta que se elija.

Todo esto se puede hacer también desde la Terminal, con el estudio abierto: `megadrive neogeo depura para codigo/principal.ns:12`, `depura paso`,
`depura vigila cuadros`, `depura lee cuadros`... `megadrive neogeo depura ayuda` las dice todas.

Medir frena un poco el emulador. Solo se mide con esas páginas a la vista, con alguna parada puesta o con una variable vigilada.

## Paso a paso

En **El juego**, **Resumen** lleva diez pasos para conocerlo todo: jugar, cambiar al protagonista, hacer un trozo de nivel, dibujar, animar, la música, contar
algo, que lo juegue SOMA, el código y sacar el cartucho. Pulsa en uno y te lleva. Se marcan solos al hacerlos, en el orden que quieras.

## Un juego desmontado

Los juegos de Neo Geo que desmonta el Deconstructor (en Consolas) también se abren aquí: salen en la lista de inicio. No tienen niveles ni personajes: a la
izquierda están su programa, en ensamblador, y sus casillas. Se pulsa **Jugar**, y en *Por dentro → Vídeo* se elige un personaje y **Dibujar en esta figura**. El
paso a paso, las paradas y las variables van como en los demás. Todo está en `docs/PARCHE_1434_NEOGEO_DESMONTADO.md`.

## Copias

La pestaña **Copias** guarda el juego entero como está. Para volver, pulsa **Volver** en la que quieras: lo que tengas en ese momento se guarda antes en otra. Hay
sitio para 40; al pasar, se va la más vieja. Son archivos de `copias/`, dentro del proyecto, y no entran en el cartucho.

## El cielo y el agua

Un nivel puede llevar, en sus ajustes:

- **Cielo en degradado**: un color distinto cada cuatro líneas, detrás de todo. Elige uno hecho (mediodía, atardecer, noche…) y ajusta el de arriba y el de abajo.
  No gasta paletas ni sprites.
- **Ondas en el fondo**: el fondo se mueve como el agua, desde la línea que digas. Cuesta un 10 % del procesador si ocupa la mitad de la pantalla. Por los bordes
  puede asomar el color de detrás: pon uno parecido.
- **Suelo en perspectiva**: un dibujo que se repite de una línea para abajo, y cada línea se mueve a su velocidad. Solo se ve: para pisarlo, casillas
  sólidas. Gasta de 21 a 28 tiras por línea.

## El juego de muestra

**Aventura: El faro dormido** es un juego terminado, hecho solo con lo que hay en «Crear juegos». Sirve para jugarlo y para ver cómo está hecho cada cosa:

| Dónde | Qué enseña |
| --- | --- |
| La playa | Carteles y personajes que hablan, barriles que se rompen y sueltan algo, tres clases de enemigo |
| El pinar | Muelles, plataformas que van y vienen, enemigos que persiguen |
| La cueva de sal | Una llave y su puerta, carámbanos que caen, un arma mejor, un enemigo escrito en NeoScript (`codigo/principal.ns`) |
| El faro | Un nivel que sube, con puntos de control |
| Tenazón | Un jefe |

## Antes de darlo por terminado

En **El juego**, la pestaña **Cartucho** lleva una lista de lo que hay que mirar: que se monta sin avisos, que los niveles se pueden pasar, que va a 60 cuadros,
que no pasa de 96 sprites por línea, los textos sin traducir, el autor, el número de juego y el código de seguridad. Pulsa en cada línea para ir a su sitio. Lo que
gasta sale de la partida que tengas abierta: juega un rato por lo más cargado antes de mirarlo.

## Si algo está mal

Sale un recuadro rojo con lo que hay que arreglar. Pulsa en cada línea para ir a su sitio. La partida que hubiera sigue en marcha. **Ctrl+Z**
deshace cualquier cambio, también quitar un nivel o cambiar un nombre.

## Con el mando

La cruceta va de un botón a otro, A pulsa, y en una barra izquierda y derecha la mueven. Start juega. El botón central pasa del juego a los editores.

## Dónde está todo

En `neogeo/<nombre>`, en tu unidad de SOMA. Son archivos de texto, PNG y WAV: se pueden cambiar también a mano (`docs/NEOGEO_JUEGO.md`). El
cartucho sale en `salida/juego.neo`; con **Exportar el cartucho**, en la pestaña Cartucho de El juego, también un archivo por chip.
