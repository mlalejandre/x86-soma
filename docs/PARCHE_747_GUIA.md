# Parche 747: Consolas guía a quien empieza

Marcador: `SOMA_747_GUIA`. Segundo parche de la hoja de ruta de la revisión de Consolas (puntos 6 a 11).

## Lo que cambia

| # | Antes | Ahora |
| --- | --- | --- |
| 6 | La bienvenida eran cuatro botones iguales en fila | Tres pasos numerados, cada uno con su botón: **1** probar un juego libre (en verde), **2** poner tus ROM en su carpeta, **3** buscarlas. Debajo, «Crear un juego» y «dile a SOMA». En ventana ancha, tres tarjetas; en estrecha, una por fila con el botón a la derecha; si la ventana es baja, sin los textos |
| 7 | Con la lista vacía salía, además, «Nada con esos filtros» | Solo la bienvenida |
| 8 | Los juegos que no tienes solo se veían más oscuros, mezclados con los tuyos al final de la última fila | Empiezan fila nueva bajo el título **DEL CATÁLOGO** («N que aún no tienes…»). Las flechas del teclado pasan de un grupo al otro |
| 8 | La ficha de un juego que no tienes no decía qué hacer | Una línea lo dice («Si tienes su ROM, pulsa Buscar en el disco…» o «es libre: descárgalo») y ese botón va resaltado |
| 9 | En la barra, «− 0 +» | «− Ranura 0 +» |
| 9 | Para saber las teclas había que abrir «Controles» | La primera vez que juegas a cada consola (en cada arranque), un recuadro abajo con sus controles y «Esc: menú». Se va con la primera tecla o a los 6 s. Mientras se ve, la imagen se pinta por el camino normal |
| 10 | Sin la BIOS, la consola fallaba al empezar el juego | ColecoVision, Neo Geo, Amstrad CPC y C64 avisan **antes**: un punto ámbar en su icono de la lista (con su globo) y, en su ficha, en la lista de sus juegos y en la ficha de cada juego, qué archivo falta y dónde ponerlo. El MSX (trae C-BIOS) y la Game Boy Advance (SOMA hace de BIOS) no avisan |
| 11 | En el menú de pausa, «Volver a la Juegoteca» y «Cerrar el juego» se confundían | Debajo de cada opción que importa, lo que pasa con la partida: «El juego te espera en pausa», «Se guarda donde ibas y se cierra», «Se pierde lo que no hayas guardado»… |

## Arreglos de paso

- **Barra de arriba jugando, en ventana estrecha:** con «Ranura 0» ya no cabía todo. Ahora la imagen y la región se quedan en su icono y, si aún no cabe, también «Juegoteca».
- **Los campos de texto devuelven el recorte de quien los pinta.** Antes `tf_render` lo quitaba al acabar, y lo que se pintaba después (la bienvenida) podía salirse de su sitio, hasta tapar la barra de mensajes.
- `hit()` devuelve si apuntó el botón. Si el recorte lo dejaba fuera, el globo de ayuda se ponía en el botón anterior.
- La disposición de la columna izquierda y el tamaño de la carátula se deciden con el alto de la ventana sin la barra de mensajes (`g_alto_fijo`). Antes cambiaban al salir y quitarse un mensaje.

## Coste

- La BIOS se busca en las mismas carpetas que al jugar, una vez por consola cada 20 s; son unos cien nombres de archivo.
- El recuadro de los controles quita el camino rápido de pintado solo durante sus 6 s.

## Pruebas

`test_mdapp_372` (+14):

- la bienvenida, con sus tres pasos y sin «Nada con esos filtros»;
- el recuadro de controles: aparece, se quita con una tecla y mientras tanto no se usa el camino rápido;
- «Ranura»;
- en la rejilla, el primero que no tienes empieza fila bajo su título, y las flechas pasan de un grupo a otro;
- la BIOS que falta, con su aviso, y que el aviso se va al poner el archivo;
- la ficha de un juego que no tienes.

Además, las pruebas de solapes del 746 en los tres tamaños, que la bienvenida nueva también pasa.

Capturas nuevas: `747_guia`, `747_falta_bios`, `747_del_catalogo` y `747_ficha_no_lo_tienes`.
