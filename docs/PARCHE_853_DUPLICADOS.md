# Parche 853: la Juegoteca quita las ROM repetidas

Marca: `SOMA_853_DUPLICADOS`.

## Qué hace

Nuevo botón **Colección** en la Juegoteca (abajo a la izquierda, junto a «Crear»; en ventanas bajas, el quinto icono). Abre la página
*Tu colección* con la sección **ROM repetidas**:

- Agrupa las ROM del mismo juego: de la misma consola y que son la misma ficha del catálogo o, si no están en él, que tienen el mismo
  título normalizado (sin las etiquetas de región, versión…). Los discos, caras y partes («(Disc 2)», «(Side B)») son juegos distintos.
- De cada juego marca en verde la que se queda (`jt_rom_puntos`, en `juegoteca.c`): volcado bueno `[!]` arriba; malos `[b]`, hacks,
  piratas, trainers, sobrevolcados, arreglados y alternativos abajo; beta, prototipo y demo abajo; la región, de España a Europa,
  Mundo, EE. UU. y Japón; una revisión un poco arriba. A igualdad, la más grande y la de Mi unidad. **Pulsando otra, se queda esa.**
- «Quitar N ROM repetidas» pregunta antes: las de Mi unidad van a la **Papelera** (se recuperan desde ella); las de un pendrive se
  **borran**; las de medios de solo lectura se quedan y se dice cuántas. Las partidas guardadas no se tocan. La lista de ROM se guarda
  sin ellas.
- Mientras se están buscando ROM no se puede quitar nada.
- Desde la terminal: `megadrive juegoteca duplicados` las lista y `megadrive juegoteca duplicados quita` las quita.

## Comprobación

- `tests/test_duplicados_853.c` (en `make test`): qué ROM gana en 12 casos (Europa a EE. UU., `[!]` a sin marcar, sin `[b1]` a
  con él, España a Europa, sin hack, sin beta, la revisión, Mundo a Japón…).
- `test_mdapp_372`: seis ROM (Sonic en EE. UU., Europa y Japón, la de Japón en un pendrive; Disc 1 y Disc 2 de otro juego; otra suelta).
  La orden lista un juego con dos de sobra y se queda la de Europa; los discos no salen; la página lo dice; pulsar la de EE. UU. la
  deja a ella; se pregunta antes y cancelar no quita nada; al aceptar, la de Europa va a la Papelera, la del pendrive se borra, la lista
  se guarda sin ellas; la orden `duplicados quita` también. Captura `853_duplicados`, sin solapes.
