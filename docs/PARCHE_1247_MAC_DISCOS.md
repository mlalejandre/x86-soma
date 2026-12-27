# Parche 1247: el disco duro sale en el escritorio de SOMA MAC

<!-- SOMA_1247_MAC_DISCOS -->

Va encima del 1246. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Al autor le arrancaban los Mac desde el disquete, pero no podía instalar el sistema: el disco duro no salía en el escritorio y el instalador acababa en un error (27-12, 18:52).

## Qué pasaba

A un Mac hay que avisarle de cada disco que se mete, y entonces lo monta. El controlador de SOMA avisaba de los que se ponían con el Mac encendido, pero no de los que ya estaban puestos al encender. El del arranque se monta solo; el disco duro y el segundo disquete, no.

## Qué cambia

- Los discos que ya están puestos se anuncian también, en cuanto el sistema ha montado el del arranque.
- El aviso se repite cada tres segundos hasta que el Mac monta el disco o, por lo menos, va a leerlo: los programas, al empezar, tiran los avisos pendientes. Un disco que se saca a la papelera no vuelve solo.
- Vale para todos los Mac, y también para la carpeta compartida.

## Comprobado

- `tests/test_mac_discos_1247.c`, en `make test`: Plus, IIcx y 512K, con el disco duro, la carpeta compartida y el segundo disquete puestos al encender, con la lista de volúmenes del Mac hecha a mano.
- **Sin comprobar**: un instalador de Apple, porque aquí no hay ni ROM ni sistema. Tampoco que después arranque desde el disco duro.

## Archivos protegidos

No toca ninguno.
