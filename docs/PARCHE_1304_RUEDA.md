# Parche 1304: el desplazamiento de las ventanas, sin saltos

<!-- SOMA_1304_RUEDA -->

Va encima del 1303.

Pedido por el autor: el desplazamiento de las ventanas daba pequeños saltos, como una rueda dentada.

## Por qué pasaba

- **El trackpad se partía en muescas.** Cada 70 unidades de los dedos (algo más de un milímetro) eran una muesca de rueda, y cada una movía la ventana 80 puntos. Despacio, iba literalmente a dientes.
- **La rueda del ratón, en una web**, arrancaba con un tirón: un tercio del recorrido en el primer cuadro, y luego frenaba. Girando seguido, iba a pulsos.
- **Las demás ventanas no animaban nada**: saltaban de 40 a 90 puntos, o tres renglones, por muesca.

## Qué cambia

Hay un solo motor para todo el escritorio (`src/ui/rueda.h` y `src/ui/gui_rueda.c`):

- **Rueda**: arranca y frena suave, en unas 17 centésimas. Si se sigue girando, la velocidad no baja entre muesca y muesca.
- **Trackpad y TrackPoint**: la ventana sigue a los dedos punto a punto, unos 20 ms por detrás. Despacio se mueve la mitad, para colocar justo un renglón; deprisa, algo más. Al levantar los dedos en marcha sigue sola y se va parando; tocar otra vez, pulsar o llevar el puntero a otro sitio la para.
- **Pantalla táctil**: en las ventanas que se desplazan por puntos, el contenido va pegado al dedo.
- **Teclado en el navegador** (flechas, AvPág): el mismo movimiento.

Lo usan todas las ventanas: navegador, Archivos (que ahora se mueve por puntos y puede quedarse a medio renglón), Ajustes, Notas, Documentos, PDF, chat, correo, noticias, Wikipedia, YouTube, Consolas... La terminal, el editor de código, la hoja y algunas listas van de renglón en renglón, pero de uno en uno y repartidos en el tiempo, no de tres en tres.

Lo que va de una en una sigue igual: acercar con Control, el zoom de una foto o del radar, pasar de diapositiva o de página de un PDF (la inercia ya no pasa páginas). A las páginas que escuchan la rueda con un script (un mapa) se les da un aviso por muesca del ratón, como en otros navegadores.

`escritorio rueda` dice cada cuánto se ha movido; `escritorio rueda off` vuelve a las muescas hasta reiniciar; `escritorio rueda dedos -6` imita dos dedos, para probarlo sin trackpad.

## Pruebas

- `tests/test_rueda_1304.c`: una muesca mueve justo una muesca, sin pasarse y sin que ningún cuadro se lleve más de la cuarta parte; girando seguido no hay pulsos; tres mil recorridos al azar llegan justos y se paran; los 80 avisos por segundo del trackpad no se notan a 60 cuadros; la inercia frena cada vez más despacio.
- `tests/test_syn_167.c`: lo que mandan los dedos, y el aviso al levantarlos.
- `tests/test_rueda_928.py`: el mismo sentido en todas las ventanas, y que ninguna vuelva a multiplicar muescas por puntos.
- En QEMU: el navegador con rueda, con dedos y con inercia, y Archivos a medio renglón y al acabar.

**Falta probarlo en el T480s**: la velocidad y la inercia están puestas por cálculo, y hay que afinarlas con el trackpad de verdad.

## Archivos protegidos

`src/user/websvc.c`, `src/arch/x86_64/web_r3.c` y `src/core/web_r3_abi.h` (si la página escucha la rueda, y sumar lo que el motor aún no ha recogido), con el permiso del 22 de diciembre de 2026 para los parches del navegador.
