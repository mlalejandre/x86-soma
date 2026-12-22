# Parche 968: JavaScript habla como los demás navegadores

<!-- SOMA_968_LENGUA -->

## Qué fallaba

Se pasaron 883 trozos de JavaScript por SOMA y por Chrome. En 100 daban cosas distintas. Los que más páginas rompían:

- **Símbolos**: por dentro son textos que empezaban por `@@`. Cualquier texto de la página que empezara igual pasaba por símbolo: Redux manda `@@redux/INIT` y fallaba en su primera línea.
- **Textos**: `s = s + x` y `objeto.texto += x` copiaban todo lo anterior en cada paso.
- **Funciones a la vez**: cada `async` a medias y cada generador ocupaba 1 MiB de pila, con un tope de 384.
- **`yield*`** no devolvía el resultado de la tarea de dentro. `const [a, b] = generador()` no acababa si el generador era infinito.
- **BigInt** daba la vuelta al pasar de 128 bits, sin avisar.
- **Funciones declaradas dentro de un bloque**: tapaban a otra del mismo nombre de fuera.

## Cómo queda

- **`web_js_i.h`, `web_js_run.c`**: el texto de una cadena se mira por un puntero. A partir de 4 KiB, `a + b` es una cabecera nueva sobre el mismo búfer, y `s.slice(n)` también. El texto de una cadena no cambia nunca.
- **`web_js_co.c`**: 32 pilas para todas las corrutinas. Cada una corre siempre en la misma dirección; si el sitio está ocupado, la parte usada de la otra (unos KiB) se guarda aparte. Si nadie puede reanudarla, el recolector la suelta.
- **`web_js_big.c`**: BigInt de cualquier tamaño.
- **`web_js_lib4.c`**: borrar en un `Map` o un `Set` deja un hueco. Quien lo está recorriendo sabe seguir aunque se junten las entradas.
- **`web_js_base.js`**: `Iterator` (`map`, `filter`, `take`...), `Promise.try`, `RegExp.escape`, `toHex`, `toBase64` y los símbolos de las expresiones regulares.
- **`web_regex.c`**: banderas `d` (dónde está cada grupo) y `v` (`[\p{L}--[a-z]]`).
- Los módulos corren en modo estricto, como manda la norma.

## Qué falta

- Los mensajes de error siguen en español; en Chrome están en inglés.
- Fechas, números y orden alfabético por idioma van en el parche siguiente.

## Cómo se comprueba

```
sh tools/banco_web/motor.sh && python3 tests/test_motor_web_959.py 968
```

`--chrome` pasa la misma página por Chrome. Con `SAN=1` se comprueba la memoria.
