# Parche 1234: el modo protegido de 16 bits, para Windows 3.x

<!-- SOMA_1234_PC_WINDOWS -->

Va encima del 1233. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Al instalar Windows 3.11 en un 486 salía «Standard Mode: Invalid DPMI return from 037F:4D1C».

## La causa más probable

`CMP memoria,registro` (códigos `38` y `39`) solo lee, pero el procesador de SOMA PC le exigía permiso de **escritura**. En modo real todo se puede escribir y no se notaba. En modo protegido el segmento de código es de solo lectura, y cualquier `cmp cs:[variable],ax` daba una falta de protección que no existe. Ese mensaje es lo que dice el extensor de Windows cuando algo falla por debajo.

Lo mismo pasaba con una página de memoria de solo lectura, así que también afectaba al modo 386 mejorado, a Windows 95 y a los extensores de los juegos.

**No se ha podido probar con Windows**: lo pone el usuario. Se ha encontrado de otra manera.

## Cómo se ha encontrado

Con un programa que hace al azar miles de situaciones de modo protegido de 16 bits (descriptores de todas las clases, anillos 1 a 3, puertas del 286 y del 386, faltas y vueltas) y ejecuta una instrucción en cada una. Corre igual en SOMA PC y en **Bochs 2.7**, un emulador independiente, y se compara todo lo que queda. `test386` no lo veía: casi todo lo hace en 32 bits.

De ahí salieron además:

- Un salto o una llamada a una tarea descrita en la tabla local se aceptaba. Ahora es una falta, como dice Intel.
- Tras un `INT` con la traza paso a paso puesta, el aviso llegaba una instrucción antes de tiempo.

Y leyendo el código:

- Un segmento que volvía vacío del modo protegido (`FS` y `GS`, casi siempre) no servía en modo real aunque se cargara otra vez.
- Una interrupción del segundo controlador que se retiraba a última hora dejaba el primero ocupado para siempre. Ahora llega como la 7, igual que en el de verdad.

## Pruebas

`test_pc_pm16_1234`, en `make test`: 8.000 situaciones, iguales que en Bochs (con el código de antes, la CPU se apaga en la 364). 90 están apuntadas como distintas a sabiendas: banderas que Intel deja sin definir, el orden de dos faltas y `ARPL`, donde manda `test386`. A mano se han pasado 220.000. `test386` sigue dando sus 44.926 líneas iguales, y las muestras del 386 real también.

## Archivos protegidos

No toca ninguno.
