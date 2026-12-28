# Parche 1286: El teclado de 102 teclas en MS-DOS

<!-- SOMA_1286_QUE_TECLADO -->

Va encima del 1285. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

El `KEYB` de MS-DOS, que pone el teclado en espanol, pregunta al teclado cual es (orden F2h) y espera que la BIOS apunte la respuesta en 0040:0096. La de SOMA PC no la entendia: tomaba los dos bytes de la contestacion por teclas (la segunda, por
una F7) y el dato se quedaba a cero. Asi, `KEYB` creia que habia un teclado antiguo, de 84 teclas. Se vio en los informes que mando el autor (`96=00`) y pasando un programa de diagnostico libre (NSSI).

## Que cambia

- La BIOS entiende la contestacion: apunta que el teclado es de 102 teclas y no la mete en la cola.
- INT 16h: que se puede pedir (09h), que teclado es (0Ah), y meter una tecla (05h) avisa si no cabe. Del 386 en adelante, como las BIOS de su epoca; en el 286, solo lo ultimo.

## Pruebas

`tests/test_pc_que_teclado_1286.c`, del 286 al Pentium MMX: la pregunta, como la hace el `KEYB` cuyo codigo publico Microsoft (MS-DOS 4, licencia MIT); que no quede nada en la cola; y que las teclas de despues, con AltGr, lleguen.

**Sin comprobar** con el `KEYB` de MS-DOS 6.22, que pone el autor.

## Archivos protegidos

No toca ninguno.
