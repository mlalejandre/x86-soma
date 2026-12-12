# Parche 722 — Consolas con iconos vectoriales

Marcador: `SOMA_722_ICONOS`

Los botones de Consolas pasan de texto a iconos dibujados con trazos suavizados. Cada uno dice su nombre en un globo al pasar el
ratón por encima, y el botón se ilumina. Solo hay texto donde dice un valor: la ranura de la partida, el filtro de imagen, la
región, el género o el orden.

## Los iconos

Están en `src/apps/md_iconos.inc`. Se dibujan con `fb_line_aa` y unos pocos círculos sobre una rejilla de 24 × 24 que se escala al
tamaño pedido, al estilo de los iconos de línea (Lucide): grosor de 2/24 del icono, puntas redondas y el color del tema. No usan
imágenes ni tablas grandes, así que se ven nítidos a cualquier tamaño.

| Icono | Dónde |
|---|---|
| Rejilla 2 × 2 | Juegoteca |
| Triángulo / dos barras | Jugar o Seguir / Pausa |
| Flecha que vuelve | Reiniciar; Buscar ROM otra vez |
| Disquete / carpeta con flecha | Guardar / Cargar partida |
| − número + | Ranura de la partida |
| Globo terráqueo | Región (o norma de TV en el 2600) |
| Monitor | Filtro de imagen |
| Cuatro esquinas / cuadros | Ajustar a la ventana / píxeles exactos |
| Altavoz / altavoz tachado | Sonido / sin sonido |
| 3 o 6 botones | Mando de 3 o de 6 botones |
| Mando (con su número) | Mandos USB |
| Teclado | Controles |
| Embudo, etiqueta, flechas | Solo los que tengo, género, orden |
| Documento / aspa | Abrir una ROM por su ruta / cerrar |
| Imagen | Carátulas |
| Carpeta | Carpeta de ROM (720) |
| Carpeta con flecha | Ordenar descargas (720) |
| Flecha hacia una bandeja | Descargar (721) |
| Estrella | Favorito |
| Chevrones | Volver, juego anterior y siguiente |
| Chip | Ficha de la consola |

## Cómo funciona

- `ibtn(x, y, w, icono, texto, globo, ...)` dibuja un botón de solo icono (con texto `0`) o de icono y texto corto, y guarda el
  nombre que va en el globo (`g_tip`, junto a `g_hit`).
- `md_app_mouse` apunta dónde está el ratón. Solo pide repintar si cambia el botón que hay debajo, así que moverlo no repinta todo
  en cada movimiento.
- `pinta_tip` dibuja el globo al final, sin salirse de la ventana.
- `boton()` (los de texto que quedan, como los interruptores del 2600) también se ilumina bajo el ratón.

La barra de juego ya cabe en 1100 px. Antes, «Ranura» y «Región auto» se pisaban.

## Pruebas

`test_mdapp_372`:

- todos los botones de la barra tienen nombre;
- con el ratón sobre «Guardar», el globo dice «Guardar partida (F5)» (captura `06p_globo_guardar`).

Las demás pruebas, que pulsan los botones por su acción, siguen pasando. Las capturas usan una línea suavizada de verdad
(`fb_line_aa` del anfitrión, por distancia al segmento).
