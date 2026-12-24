# El Observatorio: el mapa de las señales que rodean al equipo

<!-- SOMA_1062_OBS_NUCLEO -->

Los parches, por orden: 1062 núcleo de cálculo, 1063 Wi-Fi, 1064 Bluetooth, 1065 la aplicación, 1066 nombres y recorrido, 1067
preguntar y lugares, 1068 metadatos, 1069 posición del equipo, 1070 esfera y alturas, 1071 plano de la casa, 1072 movimiento,
1073 medir con la cámara, 1074 foco, 1075 hilos, 1076 grabadora y comprobación, 1077 cierre, 1078 repaso de canales. Cada uno tiene su
`docs/PARCHE_NNNN_OBS_*.md`; este documento lo explica todo junto.

<!-- SOMA_1062_OBS_NUCLEO SOMA_1063_OBS_WIFI SOMA_1064_OBS_BLUETOOTH SOMA_1065_OBS_APP SOMA_1066_OBS_NOMBRES SOMA_1066_OBS_RECORRIDO SOMA_1067_OBS_PREGUNTA SOMA_1067_OBS_LUGARES -->

Una aplicación que escucha el Wi-Fi y el Bluetooth de alrededor y enseña qué aparatos hay, a qué distancia están, quién llega y
quién se va. Se abre desde Inicio («Observatorio») o con `red observatorio`; `red observatorio demo` abre una casa inventada.

## Solo escucha

- **Wi-Fi:** barridos pasivos. No se envían sondeos (probe request).
- **Bluetooth:** exploración LE pasiva. No se piden respuestas de sondeo ni se hace Inquiry, así que los clásicos que no se anuncian en
  LE no salen. `tests/prueba_observatorio.py` comprueba que mientras escucha SOMA no le manda al adaptador ninguna orden que emita.
- No se conecta a nadie ni guarda el contenido de lo que otros transmiten: solo quién emite, su intensidad y lo que anuncia en abierto.
- Lo demás del equipo sigue igual: si está conectado a una red o tiene un ratón Bluetooth vinculado, eso sí emite.
- **Dónde se guarda:** `/etc/secreto/observatorio/` (nombres, diario, escenas). Los agentes de SOMA no leen esa carpeta y no se exporta.

## Reconocer por el nombre

Muchos Bluetooth cambian de dirección cada pocos minutos, pero algunos dicen su nombre («iPhone de Marcos», unos auriculares, una
pulsera). A esos se les reconoce por el nombre: son un solo emisor aunque cambien de dirección, con su historial, su nombre puesto
y sus apuntes en el diario. Dos aparatos con el mismo nombre se verán como uno.

- Solo se usa lo que el aparato dice de sí mismo. A los que no dicen nada no se les sigue: no se usan las técnicas que deshacen el
  cambio de dirección a partir de otros datos del anuncio.
- Muchos aparatos solo dan el nombre en la respuesta de sondeo, que hay que pedir. **Opciones > Preguntar su nombre a los Bluetooth**
  lo hace (exploración activa). Viene apagado: con él puesto, el equipo emite una pregunta a cada aparato y deja de ser solo oyente.

## Preguntarle a un emisor

En la ficha de un Bluetooth que admite conexiones, **Preguntarle quién es** conecta un momento con él, lee lo que cualquier
aparato le dice a quien se lo pide (su nombre, su fabricante y su modelo) y desconecta. No empareja, no escribe nada y no toca lo
que pida cifrado. Es una acción de la persona, emisor por emisor; nunca se hace sola. Está pensada para los aparatos propios:
conectarse a los de otros, aunque sea para leer esto, ya no es escuchar. En la consola: `bluetooth pregunta AA:BB:CC:DD:EE:FF [aleatoria]`.

## Lugares

Un lugar («Salón») es la escena de antes, que ahora aprende:

- **Lo normal de cada emisor:** su nivel medio y cuánto suele variar. Una tele que baila 9 dB no es una variación; un router que nunca
  se mueve y hoy llega 9 dB más flojo, sí (más de 3 veces su vaivén, y al menos 6 dB).
- **Los ocasionales:** el que estaba en menos de la mitad de las visitas no se echa en falta.
- **El plano:** si se guardó después de un recorrido, lleva el sitio de cada emisor. Al volver al lugar el plano se pone solo en el
  radar. Vale con el equipo donde estaba y mirando al mismo lado; al salir del lugar se quita.
- **Dónde estoy:** si lo que se oye se parece un 70 % o más a un lugar, el panel lo dice, con los cambios que haya.

Se aprende una vez por minuto mientras el parecido pasa del 80 %, así que un cambio que dura acaba siendo lo normal.

## Lo que cada emisor dice de sí mismo

Además del nombre y la intensidad, las balizas Wi-Fi y los anuncios Bluetooth llevan en abierto más datos. El Observatorio los lee
sin preguntar nada (`src/core/obs_meta.h`, lógica pura con su prueba `tests/test_obs_meta.c`):

| Dato | De dónde sale | Dónde se ve |
|---|---|---|
| Clientes conectados y ocupación del canal | elemento BSS Load de la baliza (no todos los routers lo emiten) | ficha, lista, resumen y barra bajo cada canal |
| Generación de Wi-Fi, anchura, flujos y país | elementos HT, VHT, HE, EHT y Country | ficha |
| Modelo, fabricante y nombre del aparato | WPS y elementos de Cisco y Aruba (en las balizas suele venir poco) | ficha |
| Fabricante de la radio | primer elemento de fabricante | ficha, si no hay otro |
| Tiempo encendido y reinicios | el reloj que lleva cada baliza; si vuelve a empezar, se apunta en el diario | ficha y diario |
| Huella del reloj | cuánto se adelanta o atrasa respecto al de nuestra tarjeta, en partes por millón | ficha |
| Dos emisores con la misma dirección | dos relojes distintos que se alternan | aviso en la ficha |
| Medidas de sensores | BTHome v2 sin cifrar, Ruuvi (formatos 3 y 5), telemetría Eddystone, batería | ficha y lista |
| Qué es un aparato sin nombre | servicios anunciados; tipo de mensaje de Apple; tipo de equipo de Microsoft | título, icono y ficha |
| Modelo de unos auriculares | Fast Pair, solo mientras se emparejan (número de 24 bits, sin tabla de nombres) | ficha |
| Identidad de una baliza | iBeacon (grupo y número) y Eddystone (enlace) | ficha |
| Solo LE o también clásico | banderas del anuncio | ficha |
| Cada cuánto se anuncia | el hueco más corto entre dos anuncios en 20 s | ficha |

Lo que llega y **no** se lee, a propósito: el estado de uso que emiten los móviles (bloqueado, en uso, conduciendo), que sería
vigilar a personas, y el identificador permanente de WPS, que deshace el anonimato de las direcciones aleatorias. Tampoco se ven los
sondeos de los móviles: harían falta el modo monitor y revelan las redes que cada uno recuerda.

Límites: el tiempo encendido es el del reloj de la radio, que en casi todos los routers arranca con el aparato; la huella del reloj
necesita medio minuto de balizas seguidas y no se ha medido aún con una tarjeta de verdad; el nivel de ruido de la tarjeta no se lee.

## Dónde está el equipo

Los routers no se mueven. Una vez situados (con un recorrido, o con el plano guardado de un lugar) sirven de **anclas**: de lo fuerte
que se oye cada uno sale el sitio del equipo, sin escribir coordenadas. Son anclas, sin pedirlo, los routers y los Bluetooth de
dirección fija que tampoco se mueven (teles, impresoras, altavoces); cualquier otro emisor situado se puede añadir o quitar en su
ficha, y decir si está en la planta de arriba o en la de abajo. Hacen falta tres anclas oídas que no estén en línea.

### El modelo y el cálculo (`src/apps/obs_pos.c`)

Un ancla *i* se oye desde el sitio *p* con `Pi = P0i − 10 n log10(di) − F·|plantas| + b + ei`: `P0i` es su intensidad a 1 m (sale
del recorrido y se guarda con el lugar), `ei ~ N(0, s²)` lo particular de cada camino (paredes; `s` = 5 dB) y `b ~ N(0, sb²)` un error
común a todas (cómo se sujeta el equipo; `sb` = 4 dB), que se integra y no hay que estimar. Como el sitio de cada ancla tampoco es
exacto, cada una pesa `wi = 1/(s² + [(10 n/ln 10)·ui/di]²)`, con `ui` su margen. Con los residuos `ri`:

    Q(p) = Σ wi ri² − (Σ wi ri)² / (Σ wi + 1/sb²)          −2 ln L(p) = Q(p)

Una rejilla de 48 × 48 celdas por planta (la de abajo, esta y la de arriba) guarda el logaritmo de la probabilidad de cada celda; es
un filtro de histograma: lo mismo que uno de partículas, pero sin azar y se puede dibujar. Cada segundo,
`G ← (1 − a)·G + a·(−Q/2)` con `a` = 1/4. Esa memoria que se desvanece es deliberada: quedarse quieto no da información nueva (las
paredes siguen donde estaban), así que el margen no se encoge por esperar.

Se da la media de la probabilidad, su covarianza y los radios que encierran el 50, el 68 y el 95 %. Dos comprobaciones: `chi² = Q`
en el mejor ajuste, que con el modelo cierto vale de media `N − 2`; si sale mayor, las varianzas se multiplican por `chi²/(N − 2)`
y el margen crece. Y la cota de Cramér-Rao, lo mejor que ningún método podría afinar con esas anclas.

Todo esto se ve pulsando **Cálculos** (el mapa de probabilidad, cada ancla con lo oído, lo esperado y el resto, y el resultado), y en
la ficha de cualquier emisor, **cálculo** enseña de dónde sale su distancia. En texto: `red observatorio posicion`.

### Lo que se comprueba (`tests/test_obs_pos.c`)

Con casas simuladas (4 a 7 anclas, 5 dB de desviación por las paredes, 4 dB de error común):

| Caso | Fallo medio | Dentro del radio del 50 / 68 / 95 % |
|---|---|---|
| Una planta | 2,6 m | 70 / 79 / 98 % |
| Con plantas | 2,8 m | 66 / 86 / 97 % |
| Anclas situadas con 1,2 m de error | 3,1 m | 69 / 82 / 99 % |
| Paredes peores de lo supuesto (9 dB) | 3,7 m | 52 / 65 / 97 % |

El margen que se dice se cumple, y tira a prudente. La precisión es de **metros**: es lo que da la intensidad de señal entre paredes.

### Lo demás

- **Recorrido guiado.** Al pulsar Recorrer, el programa dice adónde ir («3 pasos largos hacia delante», «a tu derecha»…): nueve
  pasos, sin escribir nada (cinco sitios, y en dos de ellos también en el suelo y en alto; ver «En el espacio»). «Hacerlo a mi manera» deja marcar los puntos a mano, como antes.
- **Puntos de medida propios.** Con el equipo situado y 12 segundos quieto, ese sitio pasa a ser un punto de medida más. Con tres o
  más se van situando solos los demás emisores; su margen incluye el de esos puntos. Lo situado a mano o por el plano no se toca.
- **Plantas.** Con todas las anclas en una planta casi no se distingue estar en otra de estar lejos (en la prueba lo nota 4 veces de
  40). Si se dice qué anclas están arriba o abajo, acierta casi siempre.
- **Un ancla que no encaja.** Cada segundo se prueba una, buscando el sitio sin ella. Si lo que se le oye se aparta más de 3,5 s
  cinco veces seguidas, y las demás encajan, se aparta del cálculo y se avisa en su ficha; vuelve si pasa un minuto encajando. Solo
  ve cambios grandes (unos 18 dB): que un router se mueva un par de metros no se distingue de una puerta cerrada.
- **Sitios con nombre.** Dentro de un lugar guardado, «Poner nombre a este sitio» guarda cómo se oye todo desde ahí («Sofá»). Después
  se reconoce comparando con el mismo modelo de errores; si no se parece a ninguno (8 dB de desajuste), no se dice ninguno.
- **En el mapa (opcional, apagado).** Con la opción puesta, y solo al pedirlo y confirmarlo, se pregunta a un servicio de posición
  por Wi-Fi: se le envían el identificador y la intensidad de hasta 24 redes fijas con nombre (nunca el nombre, ni las ocultas, ni
  las que acaban en `_nomap`) y contesta latitud, longitud y margen. El servicio se elige en `/etc/observatorio_mapa.conf` (una
  línea con su dirección; por defecto, `https://api.beacondb.net/v1/geolocate`). La dirección IP no sirve para esto: las balizas no
  la llevan, y la pública de la conexión solo sitúa la ciudad.

Se guarda con cada lugar, en `/etc/secreto/observatorio/posicion_N.txt`: sus anclas (planta, si se usan, intensidad a 1 m) y sus
sitios con nombre.

## En el espacio: la esfera y los pisos

En un piso, lo que se oye está también encima y debajo. El radar tiene dos vistas: **Plano** (la de siempre) y **Esfera**, con el
equipo en el centro. Se gira arrastrando; «Inclinada», «Desde arriba» y «De lado» la colocan de golpe.

- **La altura de cada emisor.** El disco del medio es la altura del equipo. De cada emisor con altura medida sale un palo hasta ese
  disco: lo que mide el palo es su altura. Una punta verde hacia arriba o hacia abajo dice que está en otro piso; si se sabe cuánto
  se aparta pero no hacia dónde, la punta es doble, ámbar, y se dibuja también en hueco donde estaría al otro lado. Al que no se le ha
  medido la altura se le dibuja sobre el disco, y su ficha no dice ninguna.
- **Cómo se mide.** En el recorrido guiado, en dos sitios se deja el portátil en el suelo y se levanta por encima de la cabeza (unos
  1,9 m de diferencia). A lo que está arriba se le oye mejor en alto y peor en el suelo, y al revés. El ajuste de cada emisor
  (`situa_uno`, en `obs_nucleo.c`) prueba alturas hasta unos 6 m por encima y por debajo y solo acepta una distinta de cero si mejora el ajuste más de lo
  que mejoraría por azar (prueba F al 95 % para un parámetro más, y un mínimo de 1,5 dB por punto). El signo se acepta si la altura
  contraria lo explica claramente peor; hacen falta medidas a dos alturas y seis puntos o más. Que está a la altura del equipo solo se
  afirma si un piso más allá lo explicaría claramente peor.
- **Hasta dónde llega.** Solo se nota la altura de lo que está casi encima o casi debajo: a 10 m en horizontal, subir el portátil
  1 m cambia la distancia a un emisor del piso de arriba en centímetros. En la prueba (casa simulada, 3 dB de ruido): de los que
  están arriba y cerca se dice «arriba» en 80 de 120 casos y de los de abajo «abajo» en 53 de 60; ninguno con el signo cambiado, y
  ninguno del mismo piso puesto en otro. Del resto no se dice altura.
- **Los pisos del edificio (opcional).** En Opciones se dice cuántos pisos hay encima y debajo y cuánto hay de suelo a suelo (2,8 m
  si no se toca). La esfera los dibuja, y se ocultan o se enseñan con «Pisos» en el radar. A la izquierda queda la lista de pisos,
  como los botones de un ascensor, con cuántos emisores hay en cada uno: tocar uno descarta lo de los demás pisos en todas las
  vistas (radar, lista, canales), y tocarlo otra vez lo deja como estaba. De lo que no tiene altura medida no se sabe el piso: se
  cuenta en el del equipo, y con «No se cuentan» se queda solo lo medido. Con la escala del
  radar, que aprieta lo lejano, un suelo plano se ve como un cuenco: cada punto está donde se dibujaría un emisor que estuviera ahí.
  Lo dicho también se usa: en un bajo no hay nadie debajo y en un ático nadie encima, así que si de un emisor se sabe que está a
  otra altura pero no hacia dónde, eso lo decide.
- **Decir el piso de un ancla.** En la ficha de un router o aparato fijo se puede decir que está arriba o abajo; eso manda sobre lo
  medido y se guarda con el lugar, igual que las alturas que salieron del recorrido.

## El plano de la casa (opcional)

El radar tiene una tercera vista, **Casa**: el plano de un piso a escala real (sin apretar lo lejano), con una cuadrícula de 1 m, el
equipo con su margen y los emisores situados. El piso se elige en la lista de pisos.

- **Dibujar.** «Dibujar una habitación» y arrastrar de una esquina a la opuesta; al soltar pide el nombre. Todo se ajusta a 10 cm.
- **Ajustar.** Al tocar una habitación salen lo que mide cada pared y su superficie. Se arrastra una pared (se mueve a lo ancho, sin
  torcerse), una esquina (deja de ser un rectángulo: sirve para piezas irregulares, hasta 8 esquinas) o la habitación entera. Si
  las paredes se cruzarían o queda menor de medio metro cuadrado, no se acepta y queda como estaba.
- **Repetir arriba o abajo.** Los pisos de un edificio suelen ser iguales: copia la habitación al piso de al lado.
- **Para qué sirve.** La ficha de un emisor situado dice en qué habitación cae, y la tarjeta de posición, en cuál está el equipo. En
  la esfera se dibujan las paredes de cada piso («Habitaciones» las oculta).
- **Qué no es.** El plano no entra en ningún cálculo: es un dibujo sobre los mismos ejes que la posición. Que un emisor salga en la
  cocina es tan cierto como su posición, que tiene su margen (se ve al tocarlo).

Se guarda con cada lugar (`/etc/secreto/observatorio/casa_N.txt`; el último número es el de cuando no se está en ningún lugar
guardado, y pasa al lugar al guardarlo). El modelo está en `src/apps/obs_hab.h` y la vista en `src/apps/obs_casa.inc`.

## Foco: centrarse en algo

En el radar (plano, esfera o casa), arriba a la izquierda, una ficha dice lo que se enfocaría al tocarla, de lo más concreto a lo
más amplio: el emisor elegido, la habitación elegida, el piso elegido o, si no hay nada elegido, lo que se está viendo (en la
esfera y el plano, «hasta 10 m»; en la casa, el trozo de plano a la vista). Con algo enfocado la ficha lo nombra, dice cuántas
medidas por segundo llegan de ello y se quita con la ×.

Lo que cambia de verdad (`foco_paso` y `en_foco`, en `obs_srv.c`; `iwl_obs_canales`, en `iwl_obs.inc`):

- **La Wi-Fi escucha casi siempre solo los canales de lo enfocado** (hasta 8). Tres de cada cuatro barridos son cortos, solo esos
  canales, y se repiten enseguida (a los 100 ms; al segundo si hay red puesta); el cuarto sigue siendo entero, así que lo demás no
  se pierde: se actualiza algo más despacio. Un router de fuera de tu red pasa de oírse una vez cada varios segundos a varias por
  segundo: la distancia se asienta antes y el movimiento en su línea se nota antes (cada ventana de 3 s junta medidas de sobra).
- **La rejilla del movimiento cubre solo la habitación o la zona enfocada**, con celdas de hasta 10 cm en vez de 20 o más.
- **La vista**: con una habitación, un piso o una zona, solo se enseña lo de dentro (de una habitación o una zona, lo situado); el
  plano se centra en la habitación al mayor tamaño en que quepa. Con un emisor enfocado lo demás sigue a la vista y el alcance del
  radar se ajusta a él.

Lo que no cambia: el Bluetooth ya escucha de continuo y no se acelera; una medida suelta no es más exacta, hay más. Si lo enfocado
ocupa más de ocho canales Wi-Fi, la escucha no se restringe. En la demostración, un router enfocado pasa de una medida cada 2,5 s a
3,3 por segundo. La cadencia real en el T480s está por medir (`wifi observa` dice cuántos barridos cortos lleva).

## Medir una habitación con la cámara (opcional)

En la vista Casa, «Medirla con la cámara». Es el método de un topógrafo: desde dos sitios se mide el rumbo a cada esquina y la
esquina está donde se cruzan las dos visuales. La cámara solo se enciende mientras dura; no guarda ni envía ninguna imagen.

1. **Primera vuelta.** Se apunta la raya del centro a una esquina y se marca; se gira despacio, siempre hacia el mismo lado,
   marcando cada esquina, y una referencia hacia la que se va a caminar (algo enfrente que no sea una esquina). Se cierra en la
   primera esquina.
2. **Caminar** 2, 3 o 4 pasos largos (70 cm cada uno) hacia la referencia.
3. **Segunda vuelta**, con las mismas esquinas en el mismo orden y la misma referencia.
4. **Resultado**: el dibujo con lo que mide cada pared, si cuadra con un rectángulo y cuánto se apartan las esquinas de él, qué
   esquinas quedan mal situadas (en ámbar) y un ajuste de tamaño. «Poner en el plano» la deja donde estaba el equipo, mirando al
   frente; después se mueve y se gira (5° cada vez) como cualquier otra.

Cómo se calcula (`src/apps/obs_mira.h`):

- **La cámara hace de brújula.** De cada imagen sale un perfil (cuánto cambia la luz de una columna a la siguiente, en la franja
  central). Lo que ahora está en el centro estaba s columnas a un lado en la imagen de referencia: se ha girado atan(s/f). No se
  reconoce nada de la imagen ni se buscan las esquinas: las marca la persona.
- **La vuelta se cierra**: la suma de todos los giros son 360°. De ahí sale la focal f (no hace falta saber qué cámara es) y se
  anula el error de escala del seguimiento. Si f no puede ser la de ninguna cámara, o las de las dos vueltas difieren más de un 7 %,
  la medida no vale y se repite.
- **Cada esquina**, con rumbos a y c desde los dos sitios y b lo caminado: a t = b·sen(c)/sen(c−a) del primero. Su margen sale de
  mover cada rumbo 1,5°. Con cuatro esquinas se ajusta el rectángulo que mejor cuadra: lo que se apartan de él es una comprobación
  aparte.
- **La cámara no está sobre el eje de giro** (en un portátil sobre la mesa queda unos 15 cm por detrás; en las manos, unos 35 por
  delante): lo cercano se ve pasar más deprisa o más despacio que lo lejano. Con la habitación ya calculada se deshace y se repite.

Lo que da (`tests/test_obs_mira.c`, salas dibujadas con dibujo en las paredes y trozos lisos, cámara con ruido y exposición que
cambia):

| | |
|---|---|
| La brújula, cámara sobre el eje | 0,2° de error en el peor rumbo de la vuelta |
| La brújula, cámara a 12 cm del eje, sin corregir | 1,6° |
| Esquinas, todo ideal y el eje sabido | a 6 cm (sin corregir el eje, a 27 cm) |
| Esquinas, pulso de 0,8°, pasos con un 8 % de error, eje sabido con 4 cm de error | las bien situadas, a 22–27 cm más el error de los pasos; entre un 25 y un 30 % salen avisadas como mal situadas |
| Reconocidas como rectángulo | 44 de 57; cuadradas, a 24 cm |

Lo que hay que saber:

- **El tamaño es lo menos fiable.** Es proporcional a los pasos, y además muy sensible a dónde está el eje de giro: en una prueba,
  suponer el eje a 15 cm de donde estaba encogió la habitación un 12 % sin deformarla. La forma (ángulos y proporciones) sale bien.
  Por eso el resultado trae el ajuste de tamaño: con una pared medida de verdad queda resuelto.
- **Las esquinas lejanas o casi en línea con el camino** salen mal (las dos visuales casi no se cruzan): se avisan, y si no se pueden
  situar se pide otra referencia.
- **Una pared lisa y vacía** no da nada que seguir: la barra se pone roja y hay que volver atrás; si se pierde más de un momento, la
  vuelta se empieza otra vez. Con trozos lisos y girando deprisa, en la simulación hay vueltas dadas por buenas con 20° de error en
  un rumbo: la comprobación de las dos focales y el dibujo final son la red, no una garantía.
- No se ha probado con una cámara de verdad.

## Por dónde se mueve algo (opcional, con el equipo quieto)

En la vista Casa, «Movimiento: vigilar». Sirve con el portátil quieto en un sitio y sin nadie tecleando: un cuerpo que se mueve
cerca de la línea entre un emisor fijo y el equipo hace que esa señal tiemble más que en reposo. No hay cámara ni se conecta a nada.

- **Qué señales valen.** Los routers y lo que sirve de ancla (televisor, impresora, altavoz…). Lo que se mueve por sí mismo, no.
- **Primero aprende el reposo** de cada señal: cinco ventanas de 3 s o más con al menos cuatro medidas (un router que no es el
  propio se oye cada pocos segundos: tarda cerca de un minuto). Si en ese rato pasa alguien, el reposo queda alto y se nota menos;
  se va corrigiendo solo, despacio.
- **El cálculo** (`src/apps/obs_act.h`). De cada señal, la varianza de ahora (las tres últimas ventanas) frente a la de reposo: la
  razón de verosimilitudes entre «tiembla el doble o más» y «como en reposo», en nats, acotada entre −4 y +8. Para cada celda del
  plano se suma la evidencia de las señales cuya elipse (emisor y equipo de focos) pasa por ella; las tranquilas restan, y así
  descartan sitios. De ahí salen la probabilidad de que algo se mueva (de entrada, 1 contra 9) y la zona que reúne el 68 %.
- **Lo que se ve.** Las líneas a cada señal fija (gris tranquila, ámbar si tiembla), la franja por donde es más probable (naranja
  la zona del 68 %), y arriba, «Movimiento · Cocina · 93 %» si la celda más probable cae en una habitación del plano. «Ver las
  cuentas» enseña, de cada señal, cuánto tiembla en reposo y ahora y su evidencia. En el diario queda hacia qué emisor fue.
- **Con varios emisores situados mejora:** se distinguen direcciones, y los tranquilos recortan la franja. En la prueba (casas
  simuladas, otra ley de perturbación que la que supone el programa), la zona media baja de 4,9 m² con 3 emisores a 3,6 con 6 y
  3,0 con 10; el sitio de verdad cae en lo pintado en más de 8 de cada 10 casos, con unos 5° de error de dirección y 1 a 1,3 m de
  error de sitio. En reposo avisó en falso 7 segundos de 24 000.
- **Lo que no puede.** Todas las líneas salen del equipo: a lo largo de una línea no se sabe a qué distancia, salvo que haya otro
  emisor en esa dirección más cerca o más lejos. Lo que se mueve lejos de todas las líneas no se nota. Si tiemblan casi todas, es
  junto al equipo, o es que el equipo se ha movido: no se distingue. Una señal fija sin situar que tiembla dice que algo se mueve,
  no dónde. No distingue una persona de una mascota o de una puerta, ni cuenta cuántos.
- **Si el equipo cambia de sitio** (más de 3 m, o durante un giro o un recorrido) se olvida el reposo y se aprende otra vez.

Sin comprobar en un equipo de verdad: los números de arriba son de simulación.

## Qué se puede medir y qué no

| | |
|---|---|
| Distancia | Se calcula con la intensidad (mediana de tres medidas y filtro de Kalman). Si el router dice con qué potencia emite (TPC Report), se usa. En interior, el error normal es del 50 al 100 %: por eso siempre sale su margen. Calibrar un emisor (decir a qué distancia está) lo mejora |
| Dirección | Un solo receptor no la sabe. Hasta medirla, el ángulo del radar no significa nada, y la ventana lo dice |
| Giro guiado | Se gira con el portátil en 8 pasos. El cuerpo tapa lo que queda detrás, y de comparar las 8 medidas sale la dirección aproximada. Si no está claro, no se inventa: queda con un «?» |
| Movimiento | Mira cuánto se agita la señal del propio router. Dice que algo se mueve, no qué ni dónde. Experimental |
| Recorrido | Se mide desde 3 puntos o más (mejor 5), diciendo cuántos metros se ha movido uno y sin girarse. Para cada emisor se busca el sitio que mejor explica lo oído desde todos, ajustando a la vez su potencia, que no se conoce. Sale su posición con su margen; si el margen es mayor que la distancia, no se sitúa. En la simulación, con 4 dB de sombra por camino, el error medio es de 1,5 m para lo que está a menos de 10 m; cuanto más separados los puntos, mejor |
| Altura | Solo de lo que está casi encima o casi debajo, y solo tras medir en el suelo y en alto en dos sitios del recorrido. Arriba o abajo se dice cuando la altura contraria lo explica claramente peor; si no, queda como «arriba o abajo» |
| Móviles | Por Wi-Fi solo se oyen los routers. Por Bluetooth, casi todos cambian de dirección; los que además no dicen su nombre salen como «Anónimos» y un nombre puesto a uno se pierde |

Con lo que va bien ponerle nombre es con lo de dirección fija: routers, televisores, altavoces, muchos auriculares, pulseras y balizas.

## Cómo está hecho

| Archivo | Qué hace |
|---|---|
| `src/apps/obs_nucleo.[ch]` | el cálculo, puro y en enteros: filtro de Kalman de la intensidad, distancia con margen, avisos, agenda, diario, giro, movimiento, escenas y formato de las grabaciones |
| `src/core/obs_radio.h`, `src/arch/x86_64/iwl_obs.inc` | la fuente Wi-Fi: barridos seguidos sin bloquear la conexión, las dos antenas por separado, y un anillo de balizas |
| `src/core/bt_abi.h`, `src/user/btsvc.c`, `src/core/bt.c` | la fuente Bluetooth: el proceso aislado analiza los anuncios, los promedia cada medio segundo y los deja en un anillo; el núcleo los comprueba |
| `src/apps/obs_srv.[ch]` | el servicio: un hilo que une las fuentes con el cálculo, lo guardado y la demostración |
| `src/apps/obs_radar.[ch]` | el lienzo del radar |
| `src/apps/obs_gui.[ch]` | la ventana |

**Barrer con la Wi-Fi conectada.** El barrido sale del canal del router como mucho 120 ms y vuelve otros 120 ms (como Linux con
`IWL_SCAN_TYPE_MILD`). Si la tarjeta se para, no acepta el barrido o no lo termina, el Observatorio deja de intentarlo y se queda con
las balizas del propio router. Se puede quitar en Opciones.

**Cortar.** Buscar redes, conectar o desconectar desde Ajustes corta antes el barrido en curso. Emparejar o buscar por Bluetooth
para la exploración, que sigue sola al acabar.

## Cómo convive con el resto del sistema

El núcleo de SOMA solo cambia de hilo en los puntos en que un hilo cede o se duerme, así que una cuenta de 10 ms seguida detiene
todo lo demás 10 ms (también el sonido), y un cerrojo cogido mientras se escribe en disco deja esperando a quien lo pida. El
servicio (`obs_srv.c`) está hecho para no hacer ninguna de las dos cosas:

- **De fondo.** El hilo del servicio y los de preguntar a un emisor y situar en el mapa corren con la prioridad más baja
  (`PRIO_FONDO`): nunca por delante del escritorio, la entrada ni el sonido.
- **El cerrojo, ratos cortos.** Protege los datos y se tiene cogido solo para recoger medidas y copiar resultados. Con él cogido no
  se escribe en disco ni se hacen cuentas largas.
- **Las cuentas largas, sobre una copia y sin el cerrojo.** La posición del equipo (la rejilla), situar el resto de emisores y el
  mapa del movimiento se hacen cada segundo sobre una copia de los datos, cediendo la CPU cada poco (una vez por fila de la rejilla,
  una vez por emisor). Al acabar se vuelve a coger el cerrojo y el resultado se da por bueno solo si entre tanto nadie de fuera cambió
  nada; si cambió, se tira y se hace otra vez al segundo siguiente. Leer desde la ventana no cuenta como cambio.
- **El disco, después.** Lo que hay que guardar (nombres, diario, lugares, plano, opciones) se copia a una cola y se escribe al
  soltar el cerrojo, de uno en uno y en orden. Si la cola está llena se escribe en el momento, como antes.
- **La ventana** solo copia lo último que el servicio dejó. Como las cuentas largas van sin el cerrojo, casi nunca tiene que
  esperarlo, y leer no las estropea.

`red observatorio carga` dice, del último segundo: cuánto procesador gastó el servicio, cuántas veces cedió la CPU, el rato más
largo que tuvo el cerrojo, cuántas cuentas tiró y cuántas escrituras lleva fuera del cerrojo. En QEMU, sin anclas, gasta 0,4 ms de
cada segundo y el rato más largo con el cerrojo fue de 2,5 ms. Con anclas, la cuenta de la posición lleva entre 6 y 9 ms por segundo
en el equipo de pruebas de aquí; en el T480s está por medir, y esa orden es la manera.

Lo que no cambia este trabajo: los barridos de la Wi-Fi los hace el hilo de su controlador, como antes; con el foco puesto son más
seguidos y cortos.

## Cada cuánto se oye a cada router  <!-- SOMA_1078_OBS_REPASO -->

El router propio (y los de su canal) se oyen varias veces por segundo sin barrer. A los demás solo se les oye cuando un barrido pasa
por su canal, una baliza cada vez. Medido en un T480s conectado: un barrido de todos los canales tarda 10,7 s y cada router de otro
canal llegaba una vez cada 17 s. Desde el 1078, tras un barrido entero, tres de cada cuatro miran solo los canales en los que se ha
oído algún router, y mientras se mide un punto del recorrido, todos ellos y seguidos; el punto se da por medido cuando han acabado
cinco (45 s como mucho). La comprobación del equipo prueba el foco en un router de otro canal que el propio.

## Para la prueba en un equipo de verdad: grabar y comprobar

En Opciones (y en la consola) hay dos ayudas para que una sesión de pruebas sirva para mucho.

- **Grabar lo que se oye.** Con el interruptor puesto, cada medida se apunta en memoria (hasta 1,5 MB, unos 10 minutos) y al quitarlo
  se guarda en `/usuario/observatorio_grabacion.txt` (si no hay unidad del usuario, en `/observatorio_grabacion.txt`). Lleva cada
  medida con su hora e intensidad, los puntos del recorrido (dónde dijo la persona que estaba), los cambios de foco, dónde cree el programa que está el equipo y qué dice del movimiento cada
  segundo, cómo estaba cada emisor al empezar y al acabar, y, al medir una habitación, el perfil de cada imagen de la cámara y cada
  marca. **No lleva nombres ni direcciones**: cada emisor es su número de orden en la sesión. Las notas (`obs_srv_nota`) quedan
  también. El formato está en `src/apps/obs_graba.h`, y `tests/test_obs_graba.c` comprueba que al reproducir una grabación por el
  cálculo sale lo mismo que al grabarla: eso es lo que permite ajustar los modelos con datos de verdad sin repetir la prueba.
- **Comprobar este equipo (1 minuto).** Sola: 30 s tal cual, 20 s con el foco en el router que mejor se oye (que no sea el
  propio) y 10 s sin él, grabando todo. Al acabar deja `/usuario/observatorio_informe.txt`: la Wi-Fi (barridos, cuántos cortos,
  fallos, balizas perdidas, lo que duró el último), cuántos emisores, las medidas por segundo con y sin foco, lo que gasta el
  servicio, la posición y el movimiento en números, y las notas (la última medida con la cámara, si la hubo). Sin nombres. En la
  consola: `red observatorio comprueba` y, al minuto, `red observatorio informe`.

Lo que conviene traer de una sesión en el T480s: el informe, y una grabación hecha mientras se hace el recorrido guiado, se vigila
el movimiento caminando entre el equipo y el router, y se mide una habitación con la cámara.

## Pruebas

- `tests/test_obs_nucleo.c`: el cálculo, con emisores simulados y con ruido, y archivos estropeados.
- `tests/test_obs_hab.c`: el plano de habitaciones: áreas y estar dentro contra otro método, guardar y leer, archivos rotos.
- `tests/test_obs_act.c`: el movimiento con el equipo quieto: avisos en falso, aciertos y tamaño de la zona con 3, 6 y 10 emisores.
- `tests/test_obs_mira.c`: medir con la cámara: las cuentas de ángulos, la triangulación y salas dibujadas de principio a fin.
- `tests/test_obs_graba.c`: la grabación: cada línea ida y vuelta, llena, estropeada, y reproducida da lo mismo.
- `tests/test_obs_gui.c`: el servicio y cada vista, con radios de mentira. Con una carpeta, guarda capturas.
- `tests/test_iwl_rx_447.c`: las balizas hasta el anillo y el gestor de barridos.
- `tests/prueba_observatorio.py`: entero en QEMU, con un adaptador Bluetooth simulado.

**Sin comprobar en un equipo de verdad:** la Wi-Fi (QEMU no la tiene), la precisión de las distancias, el giro, el movimiento, la
posición y las alturas.

### En el T480s

1. `wifi observa 20`, sin estar conectado. Tiene que haber varios barridos, 0 fallos y dos medidas de antena en casi todas las redes.
2. Conectado a la red de casa, otra vez `wifi observa 20`. Mirar si hay fallos y si la conexión aguanta.
3. `bluetooth enciende` y `bluetooth observa 20`.
4. Abrir el Observatorio, calibrar el router a 1 o 2 m y comprobar la distancia a otras.
5. Hacer el giro guiado con el router en un sitio conocido.
6. Hacer un recorrido de 5 puntos separados 2 o 3 m y comparar la posición del router con la de verdad.
7. `bluetooth observa 20` y `bluetooth observa 20 nombres`: cuántos dicen su nombre de cada manera.
8. `wifi observa 20`: bajo cada red, lo que dice de sí misma (Wi-Fi, clientes, tiempo encendido, modelo). Comparar los clientes y el tiempo encendido de tu router con lo que diga su página de administración.
9. `bluetooth observa 30`: bajo cada aparato, qué es, sus medidas si es un sensor y cada cuánto se anuncia.
10. Recorrer (guiado) en una habitación con el router a la vista y, al acabar, mirar Cálculos: cuántas anclas hay, el margen y si el sitio que dice es donde estás. Moverse unos metros, esperar medio minuto y volver a mirar. `red observatorio posicion` da lo mismo en texto.
11. En el recorrido guiado, hacer también los pasos del suelo y de levantar el portátil. Después, en la Esfera, mirar si lo que sabes que está en el piso de arriba o en el de abajo (la tele o el router de un vecino) sale con su palo hacia donde toca, y qué altura dice su ficha.
12. En Opciones, poner los pisos que hay encima y debajo del tuyo y comprobar que la esfera los dibuja y que «Pisos» los oculta.
13. En el radar, Casa: dibujar la habitación en la que estás midiendo dos paredes con un metro, y mirar si el equipo y el router salen dentro de la que toca.
14. Con el recorrido hecho, dejar el portátil quieto, «Movimiento: vigilar», esperar a que aprenda sin pasar cerca, y después caminar entre el portátil y el router: mirar si lo nota, hacia dónde pinta la franja y, en «Ver las cuentas», cuánto tiembla cada señal en reposo y contigo en medio. Apuntar también si avisa sin que se mueva nadie.
15. En Casa, «Medirla con la cámara» en una habitación de medidas conocidas: apuntar si la barra se mantiene verde, qué campo de visión dice (la cámara del T480s ronda los 70°), si la reconoce como rectángulo y cuánto se aparta cada pared de su medida real antes y después de ajustar el tamaño. Probar girando el portátil sobre la mesa y llevándolo en las manos.
16. Sin estar conectado, elegir el router de un vecino y «Enfocar»: apuntar las medidas por segundo que dice la ficha antes y después, y si la conexión y el resto de emisores siguen bien. Repetir conectado a tu red.
17. Con el Observatorio abierto, el recorrido hecho y «Movimiento: vigilar» puesto, reproducir música y mover ventanas: no debe haber cortes ni tirones. En la consola, `red observatorio carga`: apuntar el procesador por segundo, las cesiones y el rato más largo con el cerrojo.
18. Lo primero de todo, antes de los pasos de arriba: Opciones, «Comprobar este equipo», y guardar el informe. Y dejar «Grabar lo que se oye» puesto durante los pasos 10 a 15.

## Qué falta

- Medir con la cámara desde un tercer sitio (daría comprobación de cada esquina) y estimar el eje de giro en vez de suponerlo.
- En aarch64 el Observatorio está entero desde el 1077, pero sin radio: allí solo corre la demostración.
- La Raspberry Pi 5: su Wi-Fi todavía no alimenta el Observatorio.
- Micrófono (eco de un tono) y cámara, como sensores de apoyo.
