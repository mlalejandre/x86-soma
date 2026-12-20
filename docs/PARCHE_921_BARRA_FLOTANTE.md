# Parche 921: la barra flotante (SOMA_921_BARRA_FLOTANTE)

La barra de Horizonte deja de ser una franja entera. Ahora son tres piezas sueltas sobre el fondo, con la misma estetica de
solapa (etiqueta) que los cajones del calendario o de avisos: la pieza se pega al borde de la pantalla y se une a el con dos
curvas concavas (`hz_solapa`, que usa `hz_cj_curva` del 568).

- **SOMA** (esquina izquierda): un boton aparte con el diseno de la cabecera del panel: el orbe, «SOMA» y debajo lo que hace
  («lista para ayudarte», o la fase de lo que este haciendo, con su icono y su color). Con el raton encima o con el panel abierto
  se ilumina. Al pulsarlo sale el panel de siempre, sin cambios. Si la pantalla es estrecha, solo el orbe (con un punto de color
  si SOMA esta ocupada).
- **El dock** (en medio, centrado en la pantalla): lo abierto, un icono por ventana o por programa si se agrupan (909), con el
  mismo estilo que el dock de abajo. La ventana activa lleva una rayita en el borde de la solapa; las visibles, un punto. El numero
  de ventanas de un grupo va en una insignia. Pasar el raton enseña la miniatura como antes; clic, clic derecho, arrastrar y «+N»
  hacen lo mismo que hacian las fichas. El hueco del dock abre «Todo lo abierto»; fuera del dock es fondo y no hace nada.
  Sin nada abierto, no hay dock.
- **El estado** (esquina derecha): avisos, captura, monitor, red, bateria, hora, ayuda y apagar, como estaban.

Entre las piezas se ve el fondo de escritorio (`fb_fondo_rect`, nuevo en `fb.c`): la cache de la barra tiene en cuenta el fondo
en su firma, asi que al cambiar el fondo se vuelve a pintar. La barra sigue pudiendo ir arriba o abajo (las solapas se dan la
vuelta) y el area util de las ventanas no cambia.

Geometria en `src/ui/horizonte_geom.h`: `hz_barra_geom` da `soma`, `estado` y la zona del dock; `hz_dock_reparto` reparte los
iconos centrados en la pantalla (o arrimados si la zona no es simetrica) y deja «+N» si no caben.

Prueba: `test_hz_barra_921` (77 880 comprobaciones a 8 resoluciones, barra arriba y abajo, con y sin bateria, 0 a 40 iconos).
`test_hz_geom_471` sigue pasando sin cambios.
