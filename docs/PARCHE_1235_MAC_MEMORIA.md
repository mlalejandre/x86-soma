# Parche 1235: el Plus y el SE, sin la cara triste

<!-- SOMA_1235_MAC_MEMORIA -->

Va encima del 1234. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Con las ROM de verdad, el Macintosh IIcx arrancaba (System 6 en castellano, primera vez en el equipo del autor), pero el Plus y el SE se quedaban en la cara triste: `03FFFF` y `00000003 / 0000FFFF`, la prueba de memoria, con los dieciséis bits mal.

## La causa

Para que el puntero del Mac siga al ratón de SOMA, SOMA escribe su posición en la memoria baja del Mac (`828h` a `833h`) cuando el sistema está en marcha. Lo sabía mirando un byte, `CrsrCouple` (`8CFh`): distinto de cero, en marcha.

Pero al encender, la ROM llena toda la memoria con un dibujo para comprobarla, y ese byte deja de ser cero. SOMA escribía el puntero en medio de la prueba, y la ROM encontraba cambiado lo que acababa de escribir. Pasaba siempre, aunque no se tocara el ratón.

Ahora se mira además `ROMBase` (`2AEh`), que la ROM pone al acabar sus pruebas y dice dónde está ella: ningún dibujo da ese número.

## La lista de las ROM

Las reconocidas para más adelante ya no se repiten (había «II, II, II…») y, si no caben en una línea, ocupan dos.

## Pruebas

`test_mac_memoria_1235`: una ROM propia que hace la prueba de memoria, en el Plus, el SE y el Classic, a las cuatro velocidades, con el ratón quieto y moviéndose. Con el código de antes falla siempre en `00082C`, justo el puntero. Las dos ROM de prueba ponen ahora `ROMBase`, como las de verdad.

**Sin probar**: el arranque completo del Plus, el SE y el Classic con sus ROM.

## Archivos protegidos

No toca ninguno.
