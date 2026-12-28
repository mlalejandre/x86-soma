# Parche 1264: Muchos programas de DOS iban frenados

<!-- SOMA_1264_SIESTA -->

Va encima del 1263. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

Cuando un programa no hace más que preguntar si hay una tecla, SOMA PC deja descansar al ordenador. Pero lo decidía mal: a las diez preguntas seguidas se paraba **hasta 55 milésimas**, sin mirar qué hacía el programa entre pregunta y pregunta.

DOS pregunta por Ctrl+C cada vez que lee o escribe algo. Así que un programa que leía un archivo letra a letra, o que calculaba y miraba el teclado de vez en cuando, se pasaba casi todo el tiempo parado. Y daba igual el procesador: un Pentium MMX iba tan despacio como un 386.

| | Antes | Ahora |
|---|---|---|
| Letras leídas de una en una, en un segundo (386) | 239 | 895.000 |
| Lo mismo, en un Pentium MMX | 239 | 22.000.000 |
| El instalador de FreeDOS 1.4, hasta su primera pregunta | 31 s | 9 s |
| Lo que lleva instalado, en el Pentium MMX | 6 % a los seis minutos | 46 % a los dos y medio |

Son tiempos del ordenador emulado.

## Qué hace ahora

- Solo descansa si entre pregunta y pregunta no se ha hecho nada: ni leer, ni escribir, ni pintar, ni cuentas.
- Descansa de milésima en milésima, y de cuatro en cuatro cuando lleva rato.
- Un DOS parado sigue sin gastar apenas procesador del equipo: un 1 o 2 % de un núcleo, y un 5 % con el editor de FreeDOS abierto.

## Cómo está hecho

- `pregunta` e `int16` (`src/apps/pc_bios.c`), con las últimas INT que ya apuntaba el procesador (`ui`, que ahora guarda 64).

## Comprobado

- `test_pc_siesta_1264`: leer, calcular y no hacer nada, a tres velocidades.
- FreeDOS 1.4 completo, instalado desde su CD en un disco C: vacío, y después arrancado en el 386, el 486 y el MMX.
- **Sin comprobar**: la mejora con MS-DOS y Windows 3.1, que se tendría que notar sobre todo al instalar.

## Archivos protegidos

No toca ninguno.
