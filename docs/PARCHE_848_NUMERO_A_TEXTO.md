# Parche 848: números a texto y texto a números exactamente como V8

Marca: `SOMA_848_NUMERO_A_TEXTO`. Salió de las pruebas contra V8 del 847: no es de velocidad, pero son fallos de exactitud del
mismo código (`src/apps/web_f64.c`), que usan `String(x)`, `JSON.stringify`, `parseFloat`, `Number()`, `JSON.parse` y los
literales numéricos de los scripts.

## Qué fallaba

1. **Número a texto** (`f64_to_str`), dos casos de la norma (Number::toString, paso 5):
   - Con un empate exacto (lo que sobra es justo medio) se subía siempre; la norma pide la última cifra par. 2^-25 salía
     `2.9802322387695313e-8` y V8 da `2.9802322387695312e-8`.
   - En las potencias de dos el intervalo de redondeo es más corto por abajo, y solo se probaba el candidato redondeado: salían con
     una cifra de más (2^-77: `6.6174449004242214e-24`; V8: `6.617444900424222e-24`). 386 de cada 200 000 dobles al azar.
2. **Texto a número** (`f64_parse`):
   - Al multiplicar la mantisa por la potencia de diez se perdía el último acarreo: `Number("18446744073709552000")` daba **384**
     en vez de 2^64. Pasaba con números de 20 o más cifras cerca de potencias de dos.
   - Solo se guardaban 19 cifras; con más, a veces salía el doble de al lado (identificadores de 20 cifras en JSON, por ejemplo).

## Qué cambia

- `f64_to_str` prueba los dos candidatos de cada longitud (cortar y cortar más uno): vale cualquiera que vuelva a dar el mismo
  doble; si valen los dos, el más cercano y, a igual distancia, el de cifra par.
- `f64_parse` guarda hasta 38 cifras en 128 bits y `parse_exact` multiplica por palabras sin perder acarreos. Con más de 38 cifras,
  si los dos extremos posibles dan el mismo doble se toma ese; si no, la cifra 39 cuenta como pegajosa.

## Comprobación

`tests/test_numero_848.c` (en `make test`): 2884 números (todas las potencias de dos, sus 1,5 veces y números al azar) a texto
y vuelta, y 1008 textos de 15 a 45 cifras a número, contra lo que da node (`tests/gen_numero_848.py`). Durante el desarrollo:
200 000 dobles al azar a texto, 150 000 textos al azar y 100 000 textos con exponentes extremos (subnormales y casi infinito):
todos iguales a V8. Antes del parche fallaban 386, 52 y varios de esos casos.
