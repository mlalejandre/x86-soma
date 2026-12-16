# Parche 847: cuentas con enteros grandes (hasta 2^53) sin pasar por coma flotante

Quinto parche de la serie de velocidad del navegador. Marca: `SOMA_847_ENTEROS_53`.

## Qué pasaba

Desde el 533 las operaciones con dos enteros pequeños (|v| < 2^30) se hacen con enteros de la CPU. Fuera de ese rango todo iba
por la coma flotante de software: las marcas de tiempo (`Date.now()` ≈ 1,7·10^12), los productos y restos de números grandes y las
sumas de comprobación pasaban por `f64_add`, `f64_mul` y, sobre todo, `f64_mod` (un bucle por bit de diferencia de exponente).

## Qué cambia (en `bin_op`, `src/apps/web_js_run.c`)

- Se extrae el entero de cada operando una sola vez (`f64_es_int53`). Si los dos caben en 30 bits, se sigue como siempre.
- Si no, pero son enteros exactos de |v| < 2^53: suma, resta, producto que cabe en 64 bits, división exacta, resto y comparaciones
  se hacen en `int64`. El resultado es exacto y `jint()` lo redondea al doble más cercano, igual que la operación IEEE (que es el
  redondeo del resultado exacto). Los operadores de bits usan ToInt32 del entero (módulo 2^32), como dice la norma.
- `-0`, multiplicar por cero, divisiones no exactas, fracciones, infinitos y NaN siguen por el camino de siempre.

## Resultados (instrucciones, anfitrión)

- Bucle con marcas de tiempo (`t % 1000`, `Math.floor(t/1000) % 60`, restas y comparaciones): −13 %.
- Tarea `objetos` del banco (`x*x + y*y` y `% 7` con números de hasta 4·10^10): −5 %.
- Bucles con decimales o enteros pequeños: igual (una sola comprobación de más o de menos).

## Por qué no cambia nada

`tests/test_enteros_847.c` (en `make test`) combina 148 valores (alrededor de 2^29…2^60, negativos, ceros con signo, fracciones,
infinitos, NaN, marcas de tiempo) de dos en dos con los 19 operadores binarios: 416 176 resultados, comparados bit a bit con los de
V8 (`tests/gen_enteros_847.py` los saca de node). Todos iguales, y también iguales a los del motor de antes del parche.

De paso se vio que `String(n)` difiere de V8 en el último dígito de algunos números con empate exacto al acortar (por ejemplo
2^-25 sale `2.9802322387695313e-8` y V8 da `...312`). Es anterior a esta serie; queda anotado para otro parche.
