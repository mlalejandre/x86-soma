# Parche 1238: los programas arrancan antes y sin parar el escritorio

<!-- SOMA_1238_LANZAR_RAPIDO -->

Va encima del 1237. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Sexto de la serie de estabilidad.

## La causa

Todo lo que corre aislado (Python, js, cc, el servicio de red, los decodificadores, los emuladores...) pasa por el mismo sitio al arrancar, y ahí se copiaba el programa **byte a byte**, sin ceder la CPU. Después, para colocar sus direcciones en un sitio al azar, se buscaba la página desde el principio **por cada byte**. Con Python, que ocupa varios megas, el escritorio se paraba medio segundo.

## Qué cambia

- El programa se copia página a página, y se cede la CPU cada 256 KB si toca.
- Al colocar las direcciones, la página se busca una vez. Casi siempre es la misma que la anterior.

Medido en QEMU, la vuelta más larga del escritorio al lanzar cada uno (la cifra cambia de una vez a otra):

| | Antes | Ahora |
|---|---|---|
| Python | 540 ms | 113-121 ms |
| js | 204-523 ms | 71-140 ms |
| cc | 297 ms | 139 ms |

Lo que queda es descomprimir el programa y prepararlo por dentro.

## Pruebas

`tests/prueba_lanzar_1238.py`, en QEMU: Python seis veces y js dos, cada una en un sitio distinto de la memoria, las pruebas de los procesos aislados y la de llamadas al azar, con un límite de 250 ms (la versión anterior no lo cumple).

## Archivos protegidos

Toca `src/arch/x86_64/usermode.c`, con permiso del autor (27/12/2026).
