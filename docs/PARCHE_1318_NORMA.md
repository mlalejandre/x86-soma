# Parche 1318: JavaScript más cerca de la norma: nombres, símbolos y funciones

<!-- SOMA_1318_NORMA -->

Va encima del 1317. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Tercera tanda de fallos sacados de test262 (punto 14 del guion). Se han cogido los grupos con más pruebas que además se dan en código de verdad.

## Qué cambia

- **Nombres con escapes**: `\u{6F}` en nombres y en campos privados; un escape que no da un carácter de nombre es un error de sintaxis, y una palabra reservada escrita con escapes solo vale como nombre de propiedad.
- **Blancos de fuera de ASCII** (espacios de imprenta, el espacio chino) separan y acaban un nombre.
- **Palabras reservadas**: `var class`, `function enum(){}` y `{if}` dan error de sintaxis; `yield` sirve de nombre fuera del modo estricto.
- **Un símbolo no es un texto**: `'' + s`, `+s`, `s < 'a'` y las funciones que piden texto o número lanzan `TypeError`, como en Chrome. Antes salía la marca interna del símbolo. Como clave sigue valiendo en todas partes (`js_tokey`).
- **`name` y `length` de las funciones** no se escriben asignando, pero se pueden borrar y redefinir.
- **`Number.prototype`, `String.prototype` y `Boolean.prototype`** son objetos de su clase.
- **WeakMap y WeakSet** admiten símbolos propios y rechazan lo demás (WeakSet lo admitía todo).
- **`RegExp.prototype.compile`**, y en `BigInt64Array`: `with`, `copyWithin`, `toSorted`, `toReversed` y la herencia de `TypedArray`.

## Medido

test262 entero: **31.488 de 43.229 (72,8 %)**; la lista de las que se sabe que fallan (`tests/t262_fallan.txt`) baja de 14.476 a 11.741, contando lo que ya habían arreglado del 1314 al 1317. No falla ninguna que antes pasara.

Las webs grabadas dan los mismos mensajes de consola que antes y tardan lo mismo.

## Pruebas

`tests/web/1318/nombres.html`: 99 casos con lo que da Chrome.

## Lo que queda

- Los errores de sintaxis que se deben dar al leer el programa y no se dan (casi una cuarta parte de lo que falla): declaraciones repetidas, `let` como nombre, asignar a lo que no se puede.
- `f.length = 1` en modo estricto debe lanzar `TypeError`; aquí no hace nada.

## Archivos protegidos

Ninguno.
