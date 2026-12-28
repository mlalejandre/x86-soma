# Parche 1287: Las banderas de una division, como en un 386 de verdad

<!-- SOMA_1287_BANDERAS -->

Va encima del 1286. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

Los programas de la epoca que querian saber la marca del procesador hacian una division y miraban las banderas: un Intel las cambia y un Cyrix o un NexGen las dejan como estaban. SOMA PC las dejaba como estaban, y un programa de diagnostico libre
(NSSI) tomaba el 386 por un NexGen.

## Que cambia

`DIV` (sin signo, de 8, 16 y 32 bits) deja las banderas de la ultima resta del divisor. Los manuales las dan por indefinidas, pero en las 1.708 divisiones entre registros capturadas de un 386 de verdad (SingleStepTests/80386) las seis salen siempre asi.
Vale del 386 en adelante.

`IDIV` y `MUL` tambien dejan las suyas, pero no salen con una formula tan clara: siguen como estaban.

## Pruebas

`tests/test_pc_banderas_1287.c`: 63 divisiones de esas capturas, una de cada combinacion de banderas, en el 386, el 486, el Pentium y el Pentium MMX, y las dos preguntas con las que se distinguian los Cyrix y los NexGen.

## Archivos protegidos

No toca ninguno.

`tests/pc_pm16_1234.dat`, lo que hace Bochs en 8.000 situaciones: siete eran divisiones, y Bochs deja las banderas como estaban. Manda el 386 de verdad, asi que esas siete ya no se comparan.
