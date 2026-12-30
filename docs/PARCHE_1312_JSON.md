# Parche 1312: `JSON.stringify` y `JSON.parse`, más rápidos

<!-- SOMA_1312_JSON -->

Va encima del 1311. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Paso B2 del plan. Las webs guardan y leen su estado en JSON muchas veces por segundo.

## Qué cambia

- **Escribir:** los objetos corrientes se recorren por su forma, sin montar antes la lista de sus claves; los textos se copian de una vez hasta lo primero que haya que escapar; los enteros se escriben
  en su sitio; y `toJSON` solo se busca si puede haber alguno. Si a mitad un `toJSON` o un `get` cambia el objeto, se sigue con las claves de entonces, como manda la norma.
- **Leer:** los textos sin nada escapado se copian de una vez, los enteros no pasan por el analizador de números, y en una lista de objetos iguales el nombre que toca se sabe por el objeto anterior.
- Arreglado de paso: un campo de clase llamado `'#x'` entre comillas no es privado y se enumera.

## Medido

Una lista de mil objetos: escribirla baja de 0,75 ms a 0,16 (Chrome sin compilador, 0,11); leerla, de 0,63 a 0,40 (Chrome, 0,18). Lo que queda en la lectura es memoria: crear los objetos y recogerlos.

## Comprobado

`tests/web/1312/json.html`: 70 casos con lo que da Chrome (todo lo raro y cuarenta valores al azar, de ida y vuelta).

## Archivos protegidos

Ninguno.
