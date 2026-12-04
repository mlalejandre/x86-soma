# Parche 485 · El buscador entiende frases

Usando SOMA como cualquiera, «quiero escribir una partitura» o «escribir una carta al ayuntamiento» en el campo (del panel de SOMA
o de Inicio) solo ofrecían preguntárselo a SOMA: la búsqueda exigía que **todas** las palabras coincidieran con una aplicación, y
«quiero» o «una» no coinciden con ninguna.

## Qué cambia

| Escribes | Antes | Ahora |
|---|---|---|
| quiero escribir una partitura | Preguntárselo a SOMA · Mis archivos · Internet | Preguntárselo a SOMA · **Partituras** · ... |
| escribir una carta al ayuntamiento | Preguntárselo a SOMA · ... | Preguntárselo a SOMA · **Procesador de textos** · ... |
| necesito hacer una hoja de cálculo | Preguntárselo a SOMA · ... | ... · **Hoja de cálculo** |
| quiero ver mis fotos / mandar un correo a Juan | — | **Fotos e imágenes** / **Correo** |
| cuál es la capital de Mongolia, qué tiempo hace, escribir algo | Preguntárselo a SOMA | igual: ninguna aplicación |

- Las palabras que no dicen qué se quiere («quiero», «necesito», «una», «para», «abre», «por favor»...) no cuentan. Si alguna
  palabra es el nombre o un alias de una aplicación («partitura», «carta», «fotos», «correo»), esa aplicación se propone. Con una
  frase, **Intro sigue siendo preguntárselo a SOMA** (la frase puede ser una petición para ella): la aplicación va justo debajo, a
  un clic o una flecha. Lo que ya funcionaba («calcu», «word», «redactar un informe») puntúa igual que antes.
- «Abrir Mis archivos (para buscarlo tú)» pasa a ser «Buscarlo en Mis archivos» y no se repite si Mis archivos ya está en la lista.
- Inicio (con `escritorio lateral off`) es opaco: el saludo y el orbe del fondo ya no se transparentan.

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_hz_frases_485.c` (nueva, 18 comprobaciones: frases que nombran una aplicación, por debajo de 70 puntos; preguntas y verbos sueltos sin aplicación; lo de antes igual) | PASS |
| `tests/test_hz_catalogo_472.c` y su `.py` (la búsqueda de siempre) | PASS |
| QEMU: en el panel, las dos frases del principio proponen Partituras y Procesador de textos debajo de SOMA | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_485_hz_frases.py --revertir` y `make`.
