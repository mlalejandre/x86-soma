# Parche 726 — El jugador: el agente que lanza videojuegos

Marcador: `SOMA_726_JUGADOR`

Se le dice a SOMA lo que apetece, igual que a una persona, y Consolas lo hace al momento, sin esperar al modelo de lenguaje.
Funciona en el orbe, el chat, por voz y en la Terminal (`soma …`). Para probar en la Terminal también está
`megadrive pide <frase>`, que da la misma respuesta.

## Qué entiende

| Se dice | Qué hace |
|---|---|
| «Quiero jugar al Sonic de Mega Drive» | Abre Sonic the Hedgehog (Mega Drive, 1991) |
| «Pon el Sonic dos», «vamos a jugar a sonik» | Sonic 2; Sonic 1, aunque esté mal escrito |
| «Echemos una partida al Streets of Rage dos» | Streets of Rage 2 |
| «Pon Golden Axe» | Lo abre si lo tienes. Si no, la frase no es del jugador («pon tetris» puede ser otra cosa) |
| «Quiero jugar al Tetris de Game Boy» (sin la ROM) | Enseña su ficha y dice en qué carpeta poner la ROM |
| «Quiero jugar al 2048 de Game Boy» (libre) | Lo descarga de Homebrew Hub (con su SHA-256) y lo abre al llegar |
| «Pon el último juego», «sigue con mi partida (de Sonic)» | Vuelve a lo último, justo donde lo dejaste |
| «Sorpréndeme (con algo de Neo Geo)», «ponme un juego» | Uno de tus juegos al azar, distinto del último |
| «¿Qué juegos tengo de Mega Drive?» | Los cuenta, los nombra y los enseña en la Juegoteca |
| «Quiero jugar a la Neo Geo» | Con uno, lo abre; con varios, los nombra y pregunta; con ninguno, enseña la Juegoteca de la consola |
| «Abre la juegoteca», «quiero jugar» | Consolas, con lo último que jugaste |
| «Pausa el juego», «quita la pausa», «cierra el juego» | Lo hace. Al cerrar, guarda donde ibas |
| «Guarda la partida (en la ranura 3)», «carga la partida» | En la ranura elegida o en la de siempre |
| «Hazme un juego de Mega Drive de naves que disparan» | Abre el Programador en Crear con IA, con Mega Drive y la descripción puesta, y la IA empieza sola |

La respuesta sale en el orbe o el chat y también en la barra de Consolas. En la aplicación Agentes, «El jugador» aparece como un
especialista más, con su color, su descripción y un ejemplo para probarlo.

## Cómo entiende

`src/agent/jugador.c` es puro y se prueba en el anfitrión.

- **Normaliza la frase:**
  - quita acentos, signos y mayúsculas;
  - pasa a cifras los números dichos con letra («dos») y los romanos (II–V), como ya hacía la Juegoteca con los títulos.
- **La consola:**
  - reconoce unos 70 nombres y apodos, siempre el más largo primero, para que «Game Boy Advance» no se quede en «Game Boy»;
  - entre ellos «Mega Drive», «Genesis», «Super Nintendo», «Neo Geo Pocket Color», «PC Engine» o «TurboGrafx»;
  - el nombre sale de la frase junto con su «de la» o «en la».
- **Qué se quiere:** se mira con listas de palabras (jugar, partida, poner, cerrar, pausa, guardar, cargar, el último, al azar,
  crear…).
  - Las frases de archivos, música, vídeo, webs, ajustes o fútbol no son suyas.
  - Si solo se dice «pon» o «abre» (sin «jugar», sin «juego» y sin consola), la frase es un **QUIZÁ**: solo se atiende si es un
    juego tuyo y se parece mucho.
- **El título** es lo que queda al quitar las palabras de pedir del principio y las de cortesía del final («por favor», «ya»…).
- **Qué título se parece más** (`jug_puntua`, de 0 a 1000):
  - Cada palabra pedida tiene que estar en el título: tal cual, como principio de otra palabra, con una letra cambiada, o
    juntando o separando dos («megaman» = «mega man»). Los números tienen que ser exactos, aunque «2048» vale para «2048gb».
  - Puntúa más el título que no tiene palabras de más.
  - Un título con un número que no se pidió puntúa menos: «sonic» da Sonic 1 antes que Sonic 2.
  - Gana el título con todas las palabras exactas frente a otro que necesita una falta: «mario land 2» no es Wario Land II.
  - También se puntúa el título principal, sin el subtítulo («Super Mario Land 2» sin «6 Golden Coins»).
- **Con empate:** gana la raíz de la saga (el título que empieza más títulos del catálogo: «Sonic The Hedgehog» antes que
  «Sonic Eraser») y después el más antiguo.
- **Tus juegos antes que el catálogo:** si uno tuyo se parece casi tanto como el mejor del catálogo, se abre el tuyo.

## Dónde engancha

- **`orquesta.c`.** `orquesta_archivo()` se llama desde el agente con cada petición, antes del modelo. Lo primero que hace ahora
  es preguntar al jugador (`md_app_jugador_agente`). Así no se toca `agent.c`, que está protegido.
- **«Hazme un juego de Mega Drive…»** lo atrapaba antes el Programador de siempre, dentro de `agent.c`. Ahora lo miran antes el
  hilo del orbe y el chat (`gui_agente.c`) y la orden `soma` (`shell_agente.c`).
- **El turno de la ventana.** Lo que toca la biblioteca o la Juegoteca se hace en el turno de la ventana (`gui_turn_begin`), igual
  que los demás agentes que tocan la pantalla.

## Donde lo dejaste (ranura 9)

Al cambiar de juego o pararlo, Consolas guarda la partida en la ranura 9 (`estado_guarda_en`). «Sigue con mi partida», «pon el
último juego» y «Seguir jugando» vuelven ahí. Si no hay nada guardado, el juego empieza normal. Las ranuras 0–8 siguen siendo
tuyas.

## Pruebas

- **`test_jugador_726`** (59):
  - 40 frases;
  - la puntuación: faltas, números con letra y romanos, palabras juntas o separadas, sagas;
  - contra el catálogo de verdad: Sonic (Mega Drive), Sonic 2, Super Mario Land 2, Street Fighter II, Metal Slug y Zelda en
    GBA y SNES.
- **`test_mdapp_372`** (278, +28):
  - todas las frases de la tabla contra una biblioteca de prueba: abrir, la ficha del que no tienes (captura
    `06t_jugador_ficha`), el último, al azar, la lista, una consola sin juegos;
  - crear un juego de Mega Drive y de otra consola;
  - pausa, quitar la pausa, guardar en la ranura 3, cerrar (y la ranura 9), seguir donde lo dejaste;
  - el 2048 libre: se descarga y se abre al llegar.
- **QEMU** (`prueba_consolas_577`, md, 17 de 17): `soma pon el último juego` vuelve a jugar por el camino del agente; además
  pausa, «qué juegos tengo», el Tetris sin ROM, abrir por nombre y cerrar.
- **`test_agentes_338`** y **`test_terminal_647`/`649`** siguen bien con el especialista nuevo.
