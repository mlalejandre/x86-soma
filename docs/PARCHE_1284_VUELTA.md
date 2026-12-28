# Parche 1284: En que se queda parado un Windows

<!-- SOMA_1284_VUELTA -->

Va encima del 1283. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Para que

Los informes del autor con el 1282 descartaron la gestion de energia: ni Windows 95 ni Windows 3.1 la usan. Ensenaron otra cosa: Windows 95 sigue vivo (contesta al raton, al CD, al reloj y al sonido) y en reposo, con
alguno de sus programas esperando. Este parche no lo arregla: da los datos que faltan para saber que espera.

## Que cambia

- `abrir somapc hilos`: en que se quedo cada hilo del sistema: hace cuanto llamo al nucleo por ultima vez, desde donde, con que orden y las doce primeras palabras de su pila; y las ultimas 24 llamadas distintas. Vale con cualquier
  sistema con anillos (probado con NetBSD, donde sale un hilo por programa).
- `abrir somapc vuelta`: si un sistema no sale de un bucle, copia una vuelta entera: cada instruccion, con los registros que cambia.
- `abrir somapc caja` apunta tambien los discos que se piden por la BIOS y lo que se pide a D: y S:.
- `abrir somapc informe` lo guarda todo junto en `SOMA PC informe/INFORME.TXT`.

Solo se apunta al entrar en el nucleo con una INT, y se lee la pila si esta a mano: no provoca faltas de pagina ni cambia nada de lo que ve el programa.

## Pruebas

`tests/test_pc_vuelta_1284.c`: un bucle con otro dentro, copiado entero; y un hilo del anillo 3 con su llamada y su pila.

## Archivos protegidos

No toca ninguno.
