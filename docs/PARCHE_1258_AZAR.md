# Parche 1258: SOMA PC y SOMA MAC, a prueba de programas estropeados

<!-- SOMA_1258_AZAR -->

Va encima del 1257. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué añade

Dos pruebas nuevas en `make test`. Encienden los ordenadores con ROM, discos y programas hechos al azar, y comprueban que ninguno lee ni escribe fuera de su memoria. Un programa estropeado puede colgar el ordenador de dentro, pero no a SOMA PC ni a SOMA MAC.

- `test_azar_mac_1258`: los Mac, el Lisa, el Apple 1 y el Apple II. 60 vueltas, unos 10 segundos.
- `test_azar_pc_1258`: los seis PC. 8 vueltas, menos de un minuto.

Las dos aceptan cuántas vueltas dar, por si se quieren dejar horas. El segundo número cambia el azar en la de los Mac y dice por qué vuelta empezar en la de los PC. Con los mismos números sale siempre lo mismo, así que un fallo se puede repetir:

    ./build/tests/test_azar_mac_1258 5000
    ./build/tests/test_azar_pc_1258 5000 200

## Comprobado

No han encontrado ningún fallo: 2.500 vueltas en la de los Mac y 40 en la de los PC, además de las de `make test`, con los comprobadores de memoria y de cuentas del compilador.

No cambia nada de lo que se ve.

## Archivos protegidos

No toca ninguno.
