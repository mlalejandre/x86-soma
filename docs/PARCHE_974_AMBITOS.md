# Parche 974: variables de JavaScript en su sitio

<!-- SOMA_974_AMBITOS -->

## Qué se ha hecho

El analizador apunta qué declara cada bloque (`lex_pon`). Al entrar en él, todo aparece ya en su sitio y sin valor (`lx_mete`). Como los ámbitos ya no cambian de forma, cada identificador recuerda dónde está su variable, aunque sea de varias funciones más arriba.

Un bucle con `let` hacía una copia de sus variables en cada vuelta, por si alguien las guardaba. Ahora el analizador sabe si dentro se crea alguna función. Si no, no hay copia, y el ámbito va en la pila en vez de en el montón: menos trabajo también para el recolector.

## Qué no cambia

En las funciones con `eval` directo o `with` todo se busca por nombre, como antes. Las variables sueltas de un script (fuera de funciones) también pueden aparecer más tarde, desde otro script.
