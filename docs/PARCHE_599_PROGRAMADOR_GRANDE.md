# Parche 599 — El Programador sin el tope de 64 KB

<!-- SOMA_599_PROGRAMADOR_GRANDE -->

El Programador solo trabajaba con programas de hasta 64 KB (unas 1500–2000 líneas). Para programas serios no bastaba.

## Dónde estaba el tope

- **Programador** (`coder_core.c`, `coder_app.c`): una docena de búferes estáticos de 64 KB (prompt, respuesta, candidato, el mejor,
  el original, temporales de los normalizadores).
- **Editor de SOMA Studio** (`codeedit.c`): 256 KB de texto y 65 536 líneas fijos por ventana.
- **SOMA-LANG**: archivos de 256 KB, bytecode de 512 KB, 1024 variables, 512 funciones, 256 break/continue y 1024 llamadas
  adelantadas.
- **La petición al modelo**: sin contexto fijado con `llm-limites`, el cuerpo de la petición era de 64 KB. Al revisar un programa
  grande salía «la petición no cabe».
- **`wc`** contaba solo los primeros 4 KB (y escribía un byte fuera de su búfer si el archivo pasaba de ahí).

## El cambio

- **Programador**: programas de hasta **2 MB** (unas 50 000 líneas). Los búferes van al montón la primera vez que trabaja (unos
  20 MB, no al BSS del núcleo); si no hay memoria lo dice en vez de fallar.
- **Editor**: el texto y la tabla de líneas **crecen según hace falta** (se doblan). Tope de 32 MB de texto, sin tope de líneas.
  Una ventana con un archivo pequeño ya no reserva medio MB. Reemplazar todo, pegar y recargar calculan el sitio exacto.
- **SOMA-LANG**: archivos de 2 MB, bytecode de 8 MB, 4096 variables, 2048 funciones, 1024 break/continue y 8192 llamadas
  adelantadas. El compilador vive en el montón.
- **La petición al modelo crece con el prompt** (hasta 6 bytes por carácter, por el escapado JSON).
- **Más rápido con programas grandes**: los normalizadores miraban «¿empieza aquí ">>> "?» buscando en todo el resto del texto, una
  vez por línea. Con un programa de 1 MB eso eran minutos. Ahora es una comparación de prefijo.
- `wc` lee el archivo entero.

Python, C y JavaScript ya no tenían tope propio: el fuente pasa a su proceso de ring 3 por tamaño.

## Comprobado

- `tests/prueba_programador_grande_599.py` (nueva, QEMU): con un modelo falso, el Programador escribe un programa de Python de
  209 KB (6000 funciones, 12 000 líneas). Se comprueba con `python -s` de verdad, se guarda entero, se revisa (antes «la petición
  no cabe») y se ejecuta (4/4).
- `test_coder_grande_599` (nueva): un programa de Python de 1,3 MB (30 000 líneas) se escribe entero y, al modificarlo, va entero en
  el prompt; uno de SOMA-LANG con 3000 variables y 1500 funciones compila. Tarda 4 s (antes no acababa).
- `test_codeedit_599` (nueva): el editor abre 6 MB y 200 000 líneas, escribe al final, reemplaza todo (+2,8 MB), deshace, pega 1 MB y
  guarda, con dos ventanas independientes (13/13).
- `pruebas-lang`, `pruebas-cc`, `pruebas-js` y las del LLM, sin fallos (`test_lang_264` ahora espera el máximo de 4096). x86_64 y
  aarch64 compilan sin avisos. Necesita `make`.
