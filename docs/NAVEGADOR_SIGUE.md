# El navegador: dónde está y cómo seguir

<!-- SOMA_1020_RELEVO -->

Estado a 26 de diciembre de 2026, tras los parches 959 a 1136. <!-- SOMA_1136_WEBGL --> Para continuar, pega el mensaje de
[`EMPEZAR_SESION.md`](EMPEZAR_SESION.md) con esta última línea:

```
Lo que quiero ahora: sigue con el navegador por el apartado «En qué punto estamos» de docs/NAVEGADOR_SIGUE.md.
```

**Desde el 29 de diciembre (parche 1297)** se trabaja en la fluidez en cualquier página: plan, medidas y siguiente paso en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md). <!-- SOMA_1297_RITMO -->

## En qué punto estamos (26 de diciembre de 2026, por la tarde)

**La tanda del navegador está cerrada con el parche 1136**, a petición del autor. No hay nada a medias: todo lo empezado está entregado, y lo que queda está en «Por dónde seguir». Al volver:

1. Pedirle al autor un informe nuevo (la orden está más abajo) y comparar con la tabla de medidas.
2. Preguntarle por las dos decisiones pendientes: con qué nombre se presenta SOMA y la letra por defecto.
3. Preguntarle qué quiere primero de «Por dónde seguir»; si no lo dice, en ese orden.

**Lo que pidió el autor en esta tanda:** que las webs carguen más rápido, encargos con el modo autónomo en webs sin probar, las fotos muy grandes (1117), más agilidad al saltar en los vídeos (1118) y WebGL (1136). Dio permiso para
modificar cualquier archivo del proyecto, también los de `protected.txt`, **solo durante esa sesión**.

**Lo último que se ha hecho para cargar más rápido:**

| Parche | Qué | Medido |
|---|---|---|
| 1101 | enviar, cerrar y preguntar nombres sin parar el navegador; 32 conexiones | en QEMU a 60 ms, una página con 60 imágenes: de 9,7 a 1,3-1,9 s |
| 1104 | cifrado de las conexiones más barato y abiertas por adelantado | de unos 13 ms de cálculo por conexión a 1-2 |
| 1105 | caché como la de los demás navegadores | segunda visita: de 55 peticiones a 12 |
| 1108 | el motor ya no espera al escritorio por cada trozo de memoria; la WiFi no tira tramas; repeticiones más rápidas | El Mundo en QEMU con 4 núcleos: de 8016 esperas a 329 |
| 1110 | la WiFi manda antes lo urgente y junta los acuses; 64 preguntas de nombres a la vez; segundo servidor de nombres | en un simulador de radio: de 0,9 a 0,7 s sin vecinos; de 6,8 a 2,0 s con seis |
| 1111 | `fetch` usa la caché, y ya no recibe un 304 vacío al volver a una web (fallo del 1105) | igual que Chrome en 19 casos, también en lo que se pide al servidor |
| 1113 | un GIF o un marco que cambia repinta su sitio, no la ventana entera | idealo.es en el banco: pintar, de unos 4 s a 1,2 en los primeros 7,6 s, y casi nada después |
| 1114 | sombras y rellenos translúcidos más baratos | dos pantallas de idealo.es: de unos 53 ms a 27 |
| 1115 | la WiFi se conecta al punto más rápido de la red, no al que más se oye | sin medir en el equipo; la diferencia entre 2,4 GHz a 20 MHz y 5 GHz a 80 es de varias veces |
| 1117 | las fotos grandes o lentas, enteras y nítidas | ocho fotos de hasta 48 megapíxeles y 43 MB, en QEMU: las ocho enteras |
| 1118 | adelantar y retrasar un vídeo sin arrancar otro reproductor, y sin quedarse colgado | en QEMU, cada salto, de unos 700 ms a menos de 250 |
| 1123 | las funciones que no se usan sueltan lo analizado | memoria |
| 1125 | las formas de objeto que no usa nadie se sueltan | trivago.es, grabada y repetida: de 54 y 50 s de procesador a 23 y 21 |
| 1131 | funciones, condiciones y búsquedas en cadenas más baratas en JavaScript | ver su documento |
| 1132 | un cambio en la página repinta solo los cuadros distintos | entre 3 y 9 veces menos trabajo por cambio |
| 1135 | la WiFi usa el 5 GHz aunque vaya por un canal con radar | en el T480s: de 65 Mbit/s en 2,4 GHz a recibir a 585-650 en el canal 116 |
| 1136 | las animaciones de JavaScript van a 60 por segundo aunque dibujar cueste; y WebGL | una que tarda 13 ms en dibujarse: de 34 a 62 por segundo |

**Lo que dijeron los dos informes con el 1110 puesto** (25-12, 18:00; cola nueva y `wifi cola off`): **las webs tardan lo mismo con las dos colas**, así que la cola no era la causa de la lentitud del
informe de las 14:30. Entonces la red iba mal (nombres a 500 ms) y ahora va bien con las dos (unos 40 ms, sin pérdidas). La cola nueva se queda: en Idealo envía 1473 tramas en vez de 3800, y con la de
antes hubo una tirada y 127 esperas. Con la red bien, lo que manda es el motor.

**Lo que dijo el informe con el 1114 puesto** (25-12, 20:25): el 1113 y el 1114 van: en Idealo, pintar cuesta 0,75 s y el motor baja de 6,5 a 5,6 s. Pero la red iba peor que a las 18:00 (el mejor
segundo, de 0,9 a 1,8 MB en vez de 1,3 a 3,4) y YouTube tardó 5,7 s en verse, 3,6 de ellos bajando su programa. Está en 2,4 GHz a 20 MHz, recibiendo a 26-39 Mbit/s: ese es el techo.

**Lo que dijo el informe con el 1130 puesto** (26-12, 12:15): todo del 1115 al 1130 va en el T480s. YouTube se ve en 2,9 s (antes 5,7) e Idealo carga en 2,9 (antes 4,3); Marca y El Mundo, igual. Sigue en
2,4 GHz a 65 Mbit/s porque el 5 GHz del router está en el canal 116, con radar: de ahí sale el 1135. En Idealo el motor trabaja 6,2 s de 7,6: ese informe no llevaba el 1131 ni el 1132.

**Lo que dijo el informe con el 1135 puesto** (26-12, 14:06): 1131 a 1135 van en el T480s. La WiFi está en 5 GHz (802.11ac, 80 MHz, canal 116) y recibe a 585-650 Mbit/s; envía a 65. Marca se ve en 0,34 s y El Mundo en 0,28 (antes
0,57 y 0,56); Idealo carga en 2,3 s con el motor trabajando 5,1 (antes 6,2), y pintarla baja de 818 a 450 ms. **La red ya no es el límite: lo que manda es ejecutar JavaScript y calcular estilos.**

**El mediodía del 26:** 1136, WebGL 1 y 2 sin tarjeta gráfica ([documento](PARCHE_1136_WEBGL.md)). Para repetir las pruebas oficiales, `tools/banco_web/webgl.py`.

**La mañana del 26:** 1131 a 1135. JavaScript (el intérprete recorre el árbol y está cerca de su límite: el siguiente salto grande sería compilar a instrucciones, varios días), repintar solo lo distinto, chino, japonés
y coreano, y los renglones partidos como en Chrome.

**La noche del 25 al 26:** webs de todo tipo al lado de Chrome y encargos con el modo autónomo, y lo que fallaba, arreglado del 1119 al 1129. Los últimos salen de webs de otro estilo (wikis, documentación, webs
antiguas): tablas con todas sus rayas, la imagen de fondo de la página (no se pedía nunca), iconos en su tamaño y un analizador de HTML que da el mismo árbol que Chrome en 40 portadas y en miles de sopas de etiquetas. El 1128 arregla lo que más webs tocaba sin verse la causa: de un elemento con más de 18 clases (Tailwind) solo se miraban las primeras para lo que dependía de él.

**Pendiente de que decida el autor:**

- **Con qué nombre se presenta SOMA.** `Mozilla/5.0 (X11; SOMA) ...` hace que algunas webs lo tomen por un teléfono: la biblioteca Detectizr (rtve.es) solo da por ordenador a quien dice Windows, Macintosh, `linux` con
  `x11` o BSD. RTVE cambia su menú por el del móvil y lo deja vacío. Con `(X11; SOMA; like Linux)` no pasaría. No se ha tocado porque es lo que ven todas las webs.
- **La letra de una web que no pide ninguna:** SOMA usa una sin remates y Chrome, Times. Se ve en webs antiguas (lwn.net, berkshirehathaway.com).

**Sin comprobar en el T480s:** el 1136. Para verlo: `navegador get.webgl.org`, `navegador https://threejs.org/examples/webgl_geometry_cube.html` y `navegador https://maplibre.org/maplibre-gl-js/docs/examples/display-a-map/`.

**Lo primero que hay que pedir al autor al volver**, recién arrancado:

```
navegador diagnostico marca.com elmundo.es youtube.com idealo.es
```

Sus medidas, para comparar (se empieza a ver / carga completa / motor trabajando):

| Web | Con el 1104 | Con el 1109 (red mala) | Con el 1112, cola nueva | Con el 1112, `wifi cola off` | Con el 1114 (red regular) | Con el 1130 | Con el 1135 (5 GHz) |
|---|---|---|---|---|---|---|---|
| marca.com | 0,50 s / 4,7 s / 2,8 s | 2,8 s / 6,6 s / 2,6 s | 0,60 s / 3,7 s / 2,5 s | 0,49 s / 3,3 s / 2,4 s | 0,75 s / 3,6 s / 2,3 s | 0,57 s / 3,6 s / 2,4 s | 0,34 s / 2,9 s / 2,2 s |
| elmundo.es | 0,34 s / 2,7 s / 1,3 s | 1,8 s / 5,1 s / 1,6 s | 0,32 s / 2,7 s / 1,4 s | 0,44 s / 3,2 s / 1,5 s | 0,45 s / 3,0 s / 1,4 s | 0,56 s / 3,1 s / 1,2 s | 0,28 s / 2,5 s / 1,2 s |
| youtube.com | 2,4 s / 1,7 s / 4,6 s | no llegó a pintarse en 9,7 s | 2,6 s / 2,0 s / 4,3 s | 2,8 s / 2,6 s / 3,7 s | 5,7 s / 4,8 s / 4,2 s | 2,9 s / 2,2 s / 4,2 s | 2,4 s / 1,5 s / 3,9 s |
| idealo.es | 0,41 s / 3,3 s / 6,1 s | 0,9 s / 5,6 s / 5,0 s | 0,47 s / 3,0 s / 6,5 s | 0,54 s / 2,9 s / 6,4 s | 0,95 s / 4,3 s / 5,6 s | 0,64 s / 2,9 s / 6,2 s | 0,39 s / 2,3 s / 5,1 s |

**Para medir en la máquina de la sesión lo que hace la ventana**, no basta `velocidad.py` (no pinta ni descifra): `ENTEROS=1 sh tools/banco_web/motor.sh` y
`BANCO_VENTANA=1 build/banco_ent/motor https://... -w 1900 -h 940 -t 7600 -q`. Con `SOMA_MOTOR=.../build/banco_ent/motor`, `perfil.py` usa los nombres de ese ejecutable (con los de otro salen cambiados).

Cómo leer los renglones de red del informe:

- `Servidor de nombres: media, la peor`. Es lo que tarda él. Si es alto y `WiFi` va bien, el problema es el router o el operador. Si es bajo pero `nombres (DNS)` es alto, es el motor, que tarda en mirarlo.
- `WiFi ...`: si `recibe a` es bajo o la señal pasa de -70 dBm, es la radio. `huecos de 100 ms` son tramas que no llegaron: cada una para esa conexión. `de golpe hasta N` cerca de 248: la tarjeta se
  quedó sin sitio porque el núcleo 0 tardó en mirar (`tras ... ms sin mirar`); entonces hay que atender la tarjeta más a menudo mientras se carga. `la que más esperó`: lo que se atasca al enviar.
- `al recibir: desordenados`: muchos, con la WiFi bien, es pérdida en la línea.
- `Espera al núcleo 0: páginas N (ms); llamadas (número x veces, ms); a X MHz`. Si las páginas cuestan mucho, subir `PF_TRAMO` (`usermode.c`). Si cuestan las llamadas, juntar las de red (23 mirar,
  25 recibir, 28 avisar). La 3 es dormir y la 27 esperar trabajo: no son coste.

**Por dónde seguir, por orden de provecho:**

1. **JavaScript más rápido.** Es lo que manda ahora en YouTube e Idealo, repartido entre muchas funciones pequeñas. El intérprete recorre el árbol y está cerca de su límite: el salto es compilar cada función a instrucciones
   (varios días; entrada, `web_js_run.c`; medir con `tools/banco_web/perfil_js.py`).
2. **Fotos de móvil giradas.** No se mira la marca de orientación (EXIF) de los JPEG y pueden salir tumbadas. Corto y se nota.
3. **Lienzos con imágenes de otro sitio.** Se pueden leer (`getImageData`, `toDataURL`, texturas de WebGL) y Chrome lo impide con `SecurityError`. Es de seguridad.
4. **Formatos:** AVIF (cada vez más webs lo mandan), después HEIC y JPEG XL. Descargas de más de 2 MB de servidores sin `Range`.
5. **Tamaño de letra con decimales:** `.9rem` son 14 puntos y no 14,4. Es la causa de casi todos los renglones que aún se parten distinto que en Chrome.
6. **WebGL en escenas grandes:** leer las texturas de ocho en ocho puntos (`nivel` y `texf`, en `src/user/gl/ras.c`). Y mirar por qué en `playground.babylonjs.com` no sale la escena.
7. **Pintar por trozos lo que falta:** animaciones de CSS (`an_pinta`, en `web_anim.inc`), `canvas`, el cursor de texto y los cambios de `gen` que solo tocan un elemento.
8. **CSS que queda:** `direction` (árabe y hebreo, que tampoco tienen letra; ni el tailandés), `word-spacing`, `tab-size` (hoy un tabulador son cuatro espacios, sin alinear), `transform-style`, `writing-mode`, `hyphens`, `scrollbar-gutter`.
9. **Encargos con el modo autónomo.** **Terminados:** Steam (precio, opiniones y requisitos de un juego) y OpenStreetMap (ruta Toledo-Cuenca). **A medias:** Museo del Prado (buscar «Las Hilanderas»: sala, año y medidas; horario y
   precio). **Por probar:** lichess, boe.es, ine.es, xe.com, flixbus, justwatch, webs de recetas. Al modelo le vendría bien una acción para buscar un texto en la página, en vez de bajar muchas veces.
10. **WiFi al enviar:** va a 65 Mbit/s y sin juntar tramas (A-MPDU, en `iwl.c`; un cambio grande). Solo si se nota al subir archivos.

`pixelcounter.marca.com` y `pixelcounter.elmundo.es`: **no hay nada que arreglar**. Esos servidores firman el saludo con SHA-1 y OpenSSL también lo rechaza.

**Visto y sin arreglar:** el título de una pestaña en chino sale con «?»; lo que da `getComputedStyle` de nodos de otro documento y medir dentro de marcos en blanco; el tamaño de letra entero (`.9rem` son 14 puntos, no 14,4: algún renglón se parte en otro sitio); `getClientRects` de un enlace partido en dos renglones; un punto mal repintado en `1036_recoloca.html?s=6`; detalles de CSSOM
(`conditionText`, `CSSNestedDeclarations`, `CounterStyle`); los hilos incrustados de X; `text-box-trim`; `load` no espera a los marcos;
los campos de un `<form>` suelto dentro de una tabla van con él porque siguen dentro (Chrome lo deja vacío y lo apunta aparte).

**Webs que piden demostrar que se es una persona o bloquean lo automático** (no se prueban ni se rodean): Fnac, Leroy Merlin, Zara, Decathlon, Tripadvisor, PcComponentes, Media Markt,
Skyscanner, El País, Milanuncios, InfoJobs, Amazon, IMDb, GitHub, Booking, eBay, BlaBlaCar, Google y Wikipedia (demasiadas peticiones), seg-social.es, rae.es, eltenedor.es, stackoverflow, hm, mango, aliexpress,
etsy, nytimes, letterboxd, reddit, kayak, vueling, adidas, sephora, menéame, allrecipes, Vimeo, Worten, Unsplash, Pixabay, Openverse, as.com, orange.es, Pexels y wiki.osdev.org. El Tiempo pide pagar o aceptar.

**Error de JavaScript que no es de SOMA:** El Mundo usa `navigator.userAgentData`, que Safari y Firefox tampoco tienen (`leyendo 'mobile'`).

**Un fallo sin explicar:** al publicar el 1107 y el 1108, el arranque en QEMU del Mac del autor se quedó una vez en la etapa 4 de 13 (APIC). No se ha podido repetir: 57 arranques bien con gcc 12
y 13, 19 de ellos con la máquina ocupada, y esos parches no tocan esa etapa. La prueba cortaba a los 30 s aunque se le pidieran 90, y pudo ser solo eso, pero no está demostrado. Desde el 1109
espera lo que se le pide, repite una vez y dice en qué etapa y en qué segundo se quedó. **Si vuelve a salir «AVISO - el primer intento» en la etapa 4, es un cuelgue de verdad**: empezar por
`apic_system_start` (`apic.c`), que espera 30 ms con el TSC sin calibrar.

**Lo que ha fallado al trabajar así, para no repetirlo:** el 1101 no enlazaba en el Mac, el 1102 dejó otra prueba sin enlazar y el 1103 rompió una prueba que solo salió en la batería completa. Los
tres se habrían visto pasando `python3 tools/github_check.py` entero y `python3 tools/pruebas_rapidas.py`. Desde el 1116 la batería completa va una vez por tanda, siempre antes de publicar. Mejor menos parches y comprobados que
muchos seguidos.

`NAVEGADOR.md` cuenta los primeros parches y está anticuado en lo que admite; lo vigente es este archivo y el `CHANGELOG.md`.

## Qué va

- **Comparadas con Chrome y sin diferencias grandes:** El Mundo, Marca, Expansión, RTVE, MSN, Correos, Renfe, AEMET, Booking,
  Pinterest, Wikipedia, IKEA, y las pantallas de entrada de Instagram, Facebook, Threads, X, LinkedIn, Spotify y Netflix.
- **YouTube:** la portada carga y arranca en unos 0,75 s en el banco.
- **Vídeo:** mandos propios, varias calidades (MediaSource), pantalla completa y subtítulos (1032, 1037 y 1039).
- **Por dentro:** HTTP/2, TLS 1.3 con cifrado por hardware y TLS 1.2 para quien no tenga más, módulos, WebAssembly, workers,
  WebSocket, canvas 2D, WebGL 1 y 2, tipos de letra de la web, descargas, animaciones.

## Qué falta, por orden de provecho

1. **Pintar solo lo que cambia.** Hecho para casi todo entre el 1036, el 1113 y el 1132; lo que falta está arriba.
2. **JavaScript**: es lo que manda en las webs pesadas. Medir con `tools/banco_web/perfil.py`.
3. **Medidas con fracciones.** Los anchos van en 1/64 de punto desde el 1134; el tamaño de letra y los altos, todavía en puntos enteros.
4. **TikTok**: la barra lateral se queda a medias (`a.init is not a function`).
5. **Zalando** responde que el navegador no es compatible: lo decide su servidor por el nombre. Falta decidir si se cambia el nombre.
6. **Rejillas**: un elemento absoluto con `grid-column` se coloca respecto a toda la rejilla y no a su celda.
7. **Datos de las webs** (`indexedDB`): se pierden al cerrar el navegador.
8. **Formatos y piezas grandes**: AVIF, JPEG XL, WebGPU y las páginas con juegos de caracteres antiguos no latinos.
9. **TLS 1.2 con AES-256** y certificados P-384 en servidores que no aceptan otra cosa.

**Fuera de alcance:** música y vídeo con protección de copia (DRM): necesita un componente cerrado con licencia.

**Sin comprobar:** la página de un vídeo de YouTube, Google, Reddit, AliExpress, El País, Idealista, Media Markt y PcComponentes. Piden
demostrar que se es una persona, así que no se prueban con herramientas automáticas: hay que abrirlas a mano en el equipo.

## Los modos asistido y autónomo

Hechos en los parches 1021 a 1025. El diseño, lo que protege y lo que falta están en [`NAVEGADOR_MODOS.md`](NAVEGADOR_MODOS.md).

Vistos al probarlos y sin arreglar:

- **Tabla con barras de Wikipedia** (Lynx pardinus, «Número total de linces»): se pinta encima de la foto que flota a su derecha, y sus números, que van en cajas colocadas, no salen al copiar ni en el texto que lee SOMA.
- **`document.activeElement`** con el foco dentro de un componente: Chrome da el componente.

## Cómo se trabaja

| Para | Orden |
|---|---|
| Compilar el motor para Linux (con `SAN=1`, vigilando la memoria) | `sh tools/banco_web/motor.sh` |
| Todas las páginas de prueba (con `--chrome`, también en Chrome) | `python3 tests/test_motor_web_959.py [filtro]` |
| Ver una web en SOMA y en Chrome, lado a lado | `sh tools/banco_web/frente_a_chrome.sh foto URL` |
| Comparar lo que da una expresión de JavaScript | `sh tools/banco_web/frente_a_chrome.sh js URL "expresión"` |
| Saber qué estilos difieren en un elemento | `sh tools/banco_web/frente_a_chrome.sh estilo URL "elemento"` |
| Abrir webs de verdad en QEMU desde una sesión | `tools/banco_web/red_sesion.py` (lo explica al principio) |
| Ver cómo maneja una web tu modelo (o tú, contestando por él) | `python3 tools/banco_web/agente.py URL "encargo"` · `tools/banco_web/modelo_a_mano.py` |
| Pruebas que puede romper lo cambiado | `python3 tools/pruebas_rapidas.py --cambios HEAD` |

El método que mejor ha ido: abrir una web, mirar la foto doble, buscar el primer elemento que difiere, reducirlo a una página de diez
líneas, arreglarlo y guardar esas líneas en `tests/web/NNN_*.html`.

## Antes de entregar una tanda

Además de lo que dice `CLAUDE.md` para cada parche, una vez por tanda, sobre una copia limpia con todos aplicados:

```sh
make ci-rapido
make ARCH=x86_64 WERROR=1
make ARCH=x86_64 sbx-check
make ARCH=x86_64 sbx-check-np
make ARCH=x86_64 soak-check
```

En la tanda del 1002 al 1017 esto sacó fallos que las comprobaciones de cada parche no vieron: el FontFace de `jsrun` (1014), una prueba
que no compilaba (1015) y la pila de un hilo del núcleo (1016). Desde el 1020, `--cambios` elige también las pruebas que se lanzan con
`make objetivo`, que era el hueco por el que se colaron los dos primeros.

## Permisos del autor en archivos protegidos

Dados el 22 y el 23 de diciembre de 2026 para el navegador: `web_net.c`, `web_page.c`, `websvc.c`, `web_r3.c`, `web_r3.h`,
`web_r3_abi.h`; `tls13.c` y `tls13.h` para HTTP/2 y TLS 1.2; `tlscrypto.c` para el cifrado por hardware. Los demás archivos protegidos
siguen necesitando preguntar antes.

El 25 de diciembre dio permiso para cualquier archivo, pero solo para la sesión que acabó con el 1136: en una nueva hay que volver a preguntar.
