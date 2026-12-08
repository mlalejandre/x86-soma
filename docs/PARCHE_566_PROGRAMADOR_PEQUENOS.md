# Parche 566 — El programador, para modelos pequeños

<!-- SOMA_566_PROGRAMADOR_PEQUENOS -->

Pedido a partir de un caso real: «haz un videojuego de songoku de plataformas» en SOMA-LANG con un modelo pequeño. El
programador acababa en «No se logró un programa correcto» tras 2 de sus 7 llamadas, con el error «Línea 78: )».

## Qué pasaba

1. **El error no decía nada.** 125 sitios del compilador avisaban con un solo signo («)», «(», «,»). La causa típica:
   `plataformas.push(x, y, w, h)` (push admite un valor) o `substr` con un argumento de más. El modelo recibía «Línea 78: )».
2. **Lo que un modelo escribe con naturalidad no compilaba.** Comas finales en listas, tablas y llamadas (`[\n a,\n b,\n]`, como
   en JavaScript o Python), `push` con varios valores y llamar a una función declarada más abajo.
3. **El programador se rendía en silencio.** Si el modelo contestaba sin código (vacío o solo razonamiento, como en el parche
   565), la reparación se daba por perdida y el bucle se cortaba sin decir por qué, con presupuesto de sobra. Y si pasaba en la
   generación, decía «El modelo de lenguaje no responde | LLM no disponible».
4. **No tenía un ejemplo de juego.** Los modelos pequeños imitan el ejemplo, y para cualquier ventana se les daba un contador con
   dos botones.

## El cambio

**SOMA-LANG** (`src/lang/lang.c`). Todo programa que compilaba sigue compilando igual (mismo código; `push` de un solo valor
genera el mismo bytecode):

- Coma final antes del cierre en listas, tablas, llamadas a funciones (de usuario y del sistema) y parámetros.
- `lista.push(a, b, c)`, `push(lista, a, b, c)`: un `push` por valor, en orden.
- Llamar a una función declarada más abajo: la pasada previa apunta nombre y parámetros, la llamada se emite con la dirección
  pendiente y se rellena al acabar. Si al final no existe, el mismo error de siempre.
- Mensajes: «Sobran argumentos: se esperaba ')' y aparece ','», «Faltan argumentos: se esperaba ',' y aparece ')'», «Se esperaba
  '(' y aparece 'x'», y «Numero de argumentos incorrecto en llamada a funcion 'f': pide 2 y recibe 1».

**El programador** (`src/apps/coder_core.c`):

- Si el modelo contesta sin código, lo dice en la bitácora («El modelo ha contestado sin código (respuesta vacía o solo
  razonamiento): se le vuelve a pedir») y se lo pide otra vez recordándole que conteste con el bloque de código. Si aun así no
  contesta, para y dice por qué; ya no dice «no disponible» cuando sí responde.
- Un `<think>` sin cerrar y sin código cuenta como respuesta vacía.
- Pistas concretas para los mensajes nuevos (cuántos valores lleva cada llamada de la referencia).
- Si la tarea es un juego (juego, plataformas, arcade, snake, pong, nave, laberinto…), además del ejemplo de ventana recibe un
  **ejemplo de juego verificado**: plataformas con listas de tablas, gravedad, salto, colisiones, cámara, monedas, meta y caída.
  Compila, y en una simulación el jugador corre, salta, cae sobre las plataformas y coge una moneda.

## Comprobado

| Prueba | Resultado |
|---|---|
| `tests/test_lang_566.c` (nueva, en `make test`): comas finales, push con varios valores, llamadas adelantadas, mensajes | 34 comprobaciones, 0 fallos |
| `tests/test_coder_sim.c`: escenarios nuevos «respuesta vacía», «solo razonamiento», «comas finales y push», «sobran argumentos» (la reparación recibe el mensaje y la pista), «nunca contesta» (dice por qué) | 62 comprobaciones, 0 fallos |
| `test_lang`, `test_lang_264`, `test_coder_estructura_516`, `programador_235` | sin cambios, 0 fallos |
| QEMU con un modelo falso: 1.ª respuesta con argumentos de más, 2.ª vacía, 3.ª con comas finales y push de varios valores | «Sobran argumentos…», «se le vuelve a pedir», «Programa verificado y guardado» |

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make ci` completo, salvo `fault-check pantalla`, que ya fallaba antes.
- Aplicar sobre una copia limpia del 565, `--comprobar` y `--revertir` deja los archivos idénticos.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/lang/lang.c` | comas finales, push con varios valores, llamadas adelantadas, mensajes |
| `src/apps/coder_core.c` | respuestas vacías, pistas, ejemplo de juego |
| `tests/test_lang_566.c`, `tests/test_coder_sim.c`, `Makefile` | las pruebas |
| `README.md`, `CHANGELOG.md`, `docs/INDICE.md` | la línea, el apartado y el índice |
