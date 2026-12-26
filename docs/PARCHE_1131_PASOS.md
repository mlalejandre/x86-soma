# SOMA_1131_PASOS - menos vueltas en el JavaScript de todos los días

Se han grabado diez webs (idealo, El Mundo, Marca, FIFA, CoinMarketCap, RTVE, Aemet, BBC, As y El Corte Inglés) y se ha mirado en qué se va el tiempo. El 60 % es JavaScript, muy repartido: no hay una función culpable. Donde sí la había, se ha arreglado.

## Lo que se ha cambiado

- **`arguments` sin crear nada.** Muchísimo código pasa por un traductor que convierte los valores por defecto en `arguments.length > 1 && arguments[1]`. Cada llamada creaba una lista con sus propiedades para mirar eso y tirarla. Ahora se mira
  directamente lo que mandó quien llamó, y la lista se crea solo si alguien la pide entera. Esas llamadas cuestan menos de la mitad (3,9 ms → 1,7 ms en la prueba).
- **Buscar en cadenas de 16 en 16 letras.** `indexOf`, `includes`, `split` y `replace` iban letra a letra. El aviso de cookies de fifa.com (OneTrust, que está en miles de webs) compara cada script con una lista de 70.000 direcciones: era el
  73 % del JavaScript de esa página.
- **`replace` que no encuentra nada devuelve la misma cadena**, sin copiarla; y si cambia un trozo por otro, la escribe de una vez.
- **`structuredClone`, IndexedDB y los mensajes** copian los datos corrientes (listas, objetos, cadenas y números) sin pasar por JavaScript. En CoinMarketCap esa copia era el 7 % del JavaScript.
- **Condiciones, sumas y comparaciones** de números, `i++`, `a[i]` y las variables que ya se sabe dónde están se resuelven en el sitio, sin saltar de una función a otra. Entre un 5 y un 15 % menos en los bucles.
- Las funciones del navegador se llaman sin intermediarios.

De paso: una función con un parámetro que se llame `arguments` recibe su parámetro, y no la lista.

## Medidas

Milisegundos de procesador hasta que la página está cargada, alternando el motor de antes y el de ahora, lo mejor de tres:

| Web | Antes | Ahora |
|---|---|---|
| fifa.com | 2189 | 1913 |
| coinmarketcap.com | 5435 | 5193 |
| elcorteingles.es | 7977 | 7584 |
| rtve.es | 1265 | 1191 |
| aemet.es | 1786 | 1683 |
| marca.com, elmundo.es, idealo.es | igual, con el ruido de la medida (± 5 %) | |

O sea, entre un 5 y un 13 % en las que tienen mucho JavaScript. **El intérprete recorre el programa en forma de árbol y así ya queda poco que rascar**: el siguiente salto grande sería traducirlo a instrucciones propias, que es un trabajo de varios días.

`tools/banco_web/ritmo.html` mide veinte cosas sueltas del JavaScript, en SOMA y en Chrome.

## Pruebas

Bloque 1131 de `tests/test_motor_web_959.py`: 42 comprobaciones de `arguments`, condiciones, cuentas, cadenas y copias, y 1.500 búsquedas al azar, con lo que da Chrome.

No se ha tocado ningún archivo protegido.
