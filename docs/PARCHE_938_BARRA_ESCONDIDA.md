# Parche 938: la barra se esconde como el dock, el panel tapa el botón de SOMA y los cajones cuelgan del borde

<!-- SOMA_938_BARRA_ESCONDIDA -->

Petición del autor (21-12): «todo estaba pensado para cuando la barra superior era un sólido y ahora se ve raro; además el botón
superior izquierdo de SOMA debe ocultarse bajo el menú que se despliega al apretarlo, y el comportamiento de los docks de arriba
debe ser igual que el de abajo, permitiendo que las ventanas ocupen toda la pantalla y mostrándose al acercar el ratón o el dedo».

## Lo que se veía raro (921, barra flotante)

- Las ventanas seguían sin poder subir a la franja de la barra: una maximizada empezaba a 40 px y, entre las tres solapas, quedaba
  una franja de fondo encima de la ventana.
- Ajustes, el Calendario y el Monitor colgaban del borde de abajo de una franja que ya no existe: entre las solapas, la unión con
  la barra caía en el vacío.
- El panel de SOMA salía por debajo del botón de SOMA, que se quedaba encima, iluminado, con un hueco entre los dos.

## Lo que cambia

- **La barra se esconde como el dock de abajo** (lo de siempre ahora). Las ventanas tienen **toda la pantalla**: maximizar ocupa
  1920 × 1080 y las columnas van de arriba abajo. Cada solapa de la barra (SOMA, el dock de lo abierto y la del estado) se ve
  mientras ninguna ventana le tape el sitio, igual que el dock de abajo con «Ocultar si una ventana lo tapa». Si la tapan, se mete
  en el borde y queda una **pestaña pequeña** con un asa.
- **Sale al acercar el ratón** al borde, a lo ancho de su sitio, o sobre su pestaña. Pasa **por encima** de la ventana y se vuelve
  a meter 350 ms después de que el ratón se aleje. **Con el dedo**, tocar cerca del borde (24 px) la saca, y ese toque no llega a
  la ventana. Sale y se mete deslizándose en 180 ms, sin animación si «movimiento» está apagado.
- Mientras hay un cajón abierto, la solapa del estado (de donde sale) se queda a la vista.
- **El panel de SOMA sale del borde de la pantalla y tapa el botón de SOMA**, también con la barra fija. Su cabecera ya dice
  «Hola. ¿Qué quieres hacer?». Mientras entra y sale, la barra no pisa la parte que ocupa.
- **Ajustes, el Calendario y el Monitor cuelgan del borde de la pantalla**: una banda del color de la barra, del ancho del cajón,
  va de su título al borde, con las uniones con el borde curvadas hacia fuera como las solapas. La solapa del estado queda encima.
- `escritorio barra fija` vuelve a la barra de antes (las ventanas no suben a su franja) y `escritorio barra auto` a la que se
  esconde. Se guarda en `/etc/escritorio.conf` con la línea `BARRAMODO fija`; sin la línea, se esconde.
- Los iconos del escritorio (771) nunca van debajo de la barra, aunque se esconda.

## Cómo está hecho

- `src/ui/horizonte_geom.h` (puro, probado en el anfitrión): `hz_barra_auto`; `hz_area_util` (con la barra que se esconde, toda
  la pantalla); `hz_area_barra` (la de siempre, sin la franja: iconos del escritorio y cajones); y de cada solapa, la pestaña
  (`hz_pieza_pestana`), cuándo la llama el ratón (`hz_pieza_llama`) o el dedo (`hz_pieza_toque`), cuándo sigue cerca
  (`hz_pieza_cerca`), cuándo la tapa una ventana (`hz_pieza_tapa`) y cuánto se corre hacia el borde (`hz_pieza_corre`).
- `src/ui/gui_horizonte.c`: el estado de las tres solapas (`hzb_*`, como el del dock). `hz_geom_actual` corre la geometría de
  cada solapa según lo que se ve, así que una escondida queda fuera de la pantalla y no se puede pulsar sin tocar el código de los
  clics. `hz_barra_mueve` y `hz_barra_tick` van junto a los del dock en el bucle del escritorio; `hz_barra_toque` atiende el dedo.
  `hz_en_barra` y `hz_raton_barra` dicen si un punto cae en una solapa a la vista (o en la franja, con la barra fija), y los usan los
  clics, el rótulo, arrastrar y soltar, el tacto y los iconos del escritorio.
- **La barra encima de las ventanas** (`hz_barra_sobre`): se dibuja después de ellas, sin el fondo entre las solapas y sin
  guardar copia (debajo hay una ventana). Lo que antes la repintaba sola (la hora en el latido, el ratón por encima, lo que hace
  SOMA, la vista previa) pasa por `hz_barra_repinta`: recompone su franja con `her_refresh_zona` (807). Pintarla otra vez encima
  mezclaría dos veces los bordes suavizados. `hz_barra_pisa` le dice al latido (801) y a Consolas por trozos (802) que la barra cae
  encima de la ventana de arriba, como hace `dock_pisa` con el dock.
- `src/ui/gui_panel.c`: el panel va de `y = 0` al otro borde. `hzp_vis_x1` dice dónde acaba mientras se mueve, y la barra no
  pinta ahí.
- `src/ui/gui_cajon.c`: `hz_cajon_banda` (la banda hasta el borde, la dibuja la barra antes que las solapas). El cajón se coloca
  con `hz_area_barra`, debajo de la barra aunque se esconda, y no cuenta para esconder las solapas.

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_barra_escondida_938` (nueva): área útil fija y escondida, pestañas, ratón, dedo, cerca, tapada y cuánto se corre, a 7 resoluciones, barra arriba y abajo | 1457 comprobaciones, 0 fallos |
| `test_hz_geom_471`, `test_hz_barra_921`, `test_hz_columnas_476`, `test_dock_794` | sin cambios, 0 fallos |
| QEMU, 1920 × 1080: Calculadora maximizada ocupa 0,0 1920 × 1080 con tres pestañas arriba; el ratón arriba a la derecha saca el estado por encima; Ajustes cuelga del borde; el panel tapa el botón de SOMA; con `escritorio barra fija`, maximizada a 0,40 1920 × 1040 y el panel igual | visto en las capturas |
| `make banco-escritorio --antes 'escritorio zona comprueba'` | 31 comprobadas, 0 distintas (origin/main: 30, 1 distinta) |
| lo mismo con `escritorio opacidad 85` | 36, 0 distintas en una pasada y 38, 3 en otra (origin/main: 34, 1): intermitente, como antes |
| `--antes 'escritorio cuerpo comprueba'` | 9, 0 distintas (origin/main: 5, 0) |
| `--antes 'megadrive parcial comprueba'` | 556, 0 distintas (origin/main: 598, 0). Con opacidad 85: 382 de 383, igual que origin/main (398 de 399): ya fallaba |
| `--compara` (pantalla contra un latido completo) | idéntica punto a punto |
| coste (zona, sin opacidad): la de arriba al día / pintándola | 1024 / 62 veces (origin/main: 1027 / 60) |
| `github_check` (Mac con zig, gcc 13, gcc 15 con `pruebas_sintaxis`, gcc 12; arranques) | TODO BIEN |
| `make ci-nucleo` (arranque, cpu-matrix, sbx-check, sbx-check-np, idle, fault-check, soak) | todo OK |
| `tools/hz_recorrido.py`: el escenario «orbe» prueba ahora fija y auto; «botones» espera la maximizada a pantalla entera | puesto al día |

## Lo que no se ha podido probar

- Con el dedo en el T480s: en QEMU no hay pantalla táctil. El toque cerca del borde va por el mismo camino que un clic, con el
  contador de fotogramas táctiles (`mouse_tactil_marcos`) para saber que vino del dedo.
- Con el tema claro solo se ha mirado que compila: las solapas y la banda usan los mismos colores que la barra de siempre (`tema_c`).
- Ya fallaba antes y sigue igual: «megadrive parcial comprueba» con ventanas translúcidas (Consolas por trozos con `escritorio
  opacidad 85` no da lo mismo que pintarla entera). No es de este parche.
