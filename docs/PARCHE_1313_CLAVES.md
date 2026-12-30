# Parche 1313: las claves de un objeto, apuntadas en su forma

<!-- SOMA_1313_CLAVES -->

Va encima del 1312. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Paso B4 del plan: `Object.keys`, `Object.values`, `Object.entries`, `Object.assign` y `for (x in o)`.

- Una forma compartida (1004) no cambia nunca, así que la lista ordenada de las claves que se ven al recorrerla tampoco: la segunda vez que se pide se queda apuntada en la forma (`js_claves_mete`).
- En `for-in`, un prototipo sin nada que se enumere, que son casi todos, se pasa de largo mirando solo sus atributos.
- `for (var k in o)` y `for (k in o)` escriben en su variable sin buscarla cada vuelta.
- Arreglado: una clave borrada antes de que le toque ya no sale en el `for-in`, como en Chrome.

## Medido

La prueba de `Object.keys`, `for-in` y `hasOwnProperty` baja de 6,1 ms a 4,8. Lo que queda es el bucle en sí (paso C).

## Comprobado

`tests/web/1313/claves.html`: 45 casos con lo que da Chrome.

## Archivos protegidos

Ninguno.
