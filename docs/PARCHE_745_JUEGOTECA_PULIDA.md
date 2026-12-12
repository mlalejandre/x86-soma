# Parche 745: revisión de Consolas desde el punto de vista del jugador

Marcador: `SOMA_745_JUEGOTECA_PULIDA`.

Revisión de la interfaz de juegos con tres prioridades: la experiencia del jugador, la velocidad y fluidez, y la apariencia.
Se miraron las 73 capturas que genera `test_mdapp_372` (Juegoteca, fichas, consolas, partida, pausa, mandos, Deconstructor…)
y se midió lo que tarda en pintarse la Juegoteca con miles de juegos.

## El plan

| # | Mejora | Por qué | Estado |
| --- | --- | --- | --- |
| 1 | Los campos de una línea (buscador, ruta de la ROM, dirección de descarga) con la letra de la interfaz | Con la de ancho fijo se veían como «B u s c a r» | hecho |
| 2 | En «Todos los juegos» y en cada consola, primero los juegos que tienes | Con más de 18.000 juegos en el catálogo, los tuyos quedaban perdidos | hecho |
| 3 | «Cómo se juega» en la ficha de cada juego | Para saber las teclas había que empezar la partida y abrir «Controles» | hecho |
| 4 | La barra de mensajes termina en «…» si el texto no cabe, sin partir letras | Se cortaba a media palabra (y con UTF-8 podía quedar media letra) | hecho |
| 5 | Al empezar una partida, el aviso dice «Esc: menú» | La primera vez no está claro cómo salir o guardar | hecho |
| 6 | Al jugar, se pinta solo la imagen y en cuanto llega (parche 743) | Tirones en NES y Super Nintendo | hecho (743) |
| 7 | Buscar ROM poco a poco, sin parar el sistema (parche 742) | Con miles de ROM parecía colgado | hecho (742) |
| 8 | Normalizar los títulos del catálogo una sola vez | Al buscar, cada tecla vuelve a normalizar 18.000 títulos (unos 15 ms) | pendiente |
| 9 | Notas y descripción (campos de varias líneas) con la letra de la interfaz | Hace falta medir cada línea al partirla | pendiente |
| 10 | Vista previa en movimiento en la tarjeta (el último cuadro jugado) | Ayuda a reconocer los juegos sin carátula | pendiente |

## Lo hecho

- **Letra de la interfaz en los campos de una línea.** `struct tfield` tiene un modo proporcional, `prop`, solo para una
  línea.
  - El cursor, la selección y el clic se miden con `wf_width64`.
  - El resto de SOMA sigue con la letra de ancho fijo, porque no pone `prop`.
  - En Consolas lo usan el buscador, la ruta de la ROM y la dirección de descarga.
- **Los tuyos, delante.** `it_cmp_tengo`: en «Todos los juegos» y en la lista de cada consola, primero los juegos con ROM y
  luego el resto. Dentro de cada grupo se mantiene el orden elegido: título, año o nota. Favoritos, Recientes y Mis juegos no
  cambian.
- **Cómo se juega.** Debajo de la descripción, si cabe, salen hasta seis controles de la consola de ese juego: los de
  `emu_sis.controles`, sin Pausa, Guardar y demás.
- **«…» en la barra de mensajes.** `tx_corto` busca el corte por mitades, en vez de quitar letras de una en una, y no parte una
  letra UTF-8. Admite textos de hasta 400 bytes; antes eran 120.
- **«Esc: menú»** al final del aviso de cada partida.

## Velocidad medida

- Pintar la Juegoteca entera con 6.000 ROM y 18.000 juegos de catálogo: unos 5,5 ms con -O2 y unos 12 ms con ASan. La prueba
  falla si pasa de 100 ms.
- Rehacer la lista (cambiar de vista o buscar): unos 40 ms con ASan. Se puede bajar con la mejora 8 del plan.

## Pruebas

`test_mdapp_372` (+2):

- en «Todos los juegos», los juegos con ROM van delante de los demás;
- pintar la Juegoteca con miles de juegos no tarda.

Además, las 73 capturas, revisadas a ojo.
