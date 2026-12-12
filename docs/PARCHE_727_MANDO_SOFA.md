# Parche 727 — Consolas desde el sofá

Marcador: `SOMA_727_MANDO_SOFA`

Este parche sale de revisar Consolas como alguien que la abre por primera vez: un mando en la mano, sin teclado cerca y sin
saber qué es una ROM.

## Menú de pausa

Antes, la pausa era un cartel con atajos de teclado. Ahora es un menú con siete opciones grandes:

| Opción | Qué hace |
|---|---|
| Continuar | Sigue jugando |
| Guardar partida (ranura N) | Guarda y se queda en pausa, para que se vea el aviso |
| Cargar partida (ranura N) | Carga y sigue |
| Reiniciar | Reinicia el juego |
| Controles | Enseña los controles |
| Volver a la Juegoteca | Vuelve a la Juegoteca; el juego espera en pausa |
| Cerrar el juego | Cierra el juego y guarda donde ibas (ranura 9, parche 726) |

- **Ratón:** clic en la opción.
- **Teclado:** flechas, Intro; Esc sigue jugando.
- **Mando:** cruceta, A; B, Start o el botón central siguen jugando.
- La opción elegida se resalta en azul; «Cerrar el juego», en rojo.

## La Juegoteca con el mando

Fuera del juego, el mando maneja Consolas igual que el teclado:

| Botón | Qué hace |
|---|---|
| Cruceta | Mueve por las tarjetas (y por la ficha). Si se deja pulsada, repite: la primera vez a los 380 ms y luego cada 110 ms |
| A | Abre la ficha; dentro de la ficha, juega. La primera vez solo enseña dónde estás |
| Start | Juega directamente desde la tarjeta |
| B | Vuelve atrás o sale del buscador |
| Y | En la ficha, marca o quita el favorito |
| L / R | La vista anterior o la siguiente de la barra lateral: tus juegos, todos, favoritos, recientes, los libres y cada consola, en el orden de la barra |
| Botón central | Si hay un juego esperando, vuelve a él |

Mientras se juega, el mando es de la consola emulada; solo el botón central es de Consolas (pausa).

## Bienvenida y juegos libres

- **Sin juegos**, el principio de la Juegoteca ya no es una frase cortada por la derecha. Es una bienvenida con tres botones:
  - **Juegos libres**;
  - **Carpeta de ROM**;
  - **Crear un juego**.

  Debajo, la pista «O dile a SOMA: «quiero jugar al Tetris»».
- **Vista nueva «Juegos libres»** en la barra lateral, con su número (65) en verde: los juegos de aficionados con licencia libre
  (Homebrew Hub).
- **Botón «Gratis»** en la tarjeta de cada juego libre que no se tiene: lo descarga (comprobando su SHA-256) y, al llegar, lo abre.
  También con Espacio o Start. Así se puede jugar sin tener ninguna ROM.

## Buscar con faltas

Si lo que se escribe en el buscador no está tal cual, se enseña lo más parecido, con el mismo criterio que usa el jugador
(parche 726). Un aviso amarillo dice «No hay nada que se llame «…»: esto es lo más parecido». Por ejemplo, «sonik the hedjehog»
encuentra los Sonic.

## Continuar donde lo dejaste

Si un juego tiene partida en la ranura 9, el botón de «Seguir jugando» dice **Continuar**, con «donde lo dejaste» debajo, y la
carga al abrir el juego.

## Cargando

Mientras llega un juego (los discos tardan unos segundos), la pantalla enseña su título y tres puntos que se mueven, en lugar de
un «Cargando…» suelto.

## Pruebas

**`test_mdapp_372`** (301, +23):
- **Menú de pausa:** sus siete botones; bajar y guardar; Esc; volver a la Juegoteca y regresar; de la primera opción a la última
  con «arriba»; cerrar el juego.
- **Mando Xbox 360:**
  - A enseña la tarjeta; la cruceta abajo baja una fila; la derecha no repite enseguida y sí si se deja pulsada;
  - RB y LB cambian de vista; A abre la ficha; B vuelve.
- **Juegos libres:** la vista con los 65 y el botón «Gratis».
- **Bienvenida** sin juegos.
- **Buscar con faltas** y vuelta a todo al borrar.
- **«Cargando».**
- Capturas: `06u_menu_pausa`, `06v_juegos_libres`, `06w_bienvenida`, `06x_busqueda_faltas`, `06y_cargando`.

**QEMU** (md, a26, gb, mdpy, neogeo): 58 de 58.
