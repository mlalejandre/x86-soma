# Parche 565 — «El modelo no ha contestado» cuando sí contestó: los modelos que razonan

<!-- SOMA_565_IA_SIN_RAZONAR -->

Corrige el fallo de Partituras con IA que decía que el modelo no estaba («La IA no ha contestado: El modelo de lenguaje no ha
contestado (mira Ajustes > Inteligencia artificial)») con el modelo funcionando. El mismo fallo estaba en Documentos, Hoja de
cálculo, Oficina, Noticias, Problemas e Investigar.

## Qué pasaba

Un modelo que razona antes de contestar (los «thinking»: Qwen3, DeepSeek-R1, etc.) puede gastar todo el espacio de salida en el
razonamiento. Componer una partitura (contar las duraciones de cada compás) es justo el tipo de tarea en que más razona, y
Partituras le daba 3.000 tokens. El servidor devuelve entonces el contenido vacío (el razonamiento va aparte, en
`reasoning_content`), o el motor local el `<think>` sin cerrar. Cada aplicación quitaba el razonamiento (`it_sin_razonamiento`),
se quedaba sin nada y lo daba por fallido; como no había ningún error registrado, enseñaba «el modelo no ha contestado».

## El cambio

`llm_chat_texto()` (`src/agent/llm.c`): como `llm_chat_ex`, pero solo vale si queda respuesta tras quitar el razonamiento. Si no
queda, pide otra vez, una sola, con el doble de espacio de salida y la instrucción de contestar directamente con el resultado. Si
tampoco, el error dice lo que ha pasado: «el modelo ha devuelto solo su razonamiento, sin la respuesta (se le acabó el espacio de
salida razonando). Prueba con una petición más corta, sube la salida con llm-limites o usa un modelo sin razonamiento».

La usan Partituras (`partitura_ia.c`), Documentos (`doc_ia.c`), Hoja de cálculo (`hoja_ia.c`), Oficina (`oficina.c`), Noticias
(`noticias.c`, dos sitios) e Investigar (`shell_investiga.c`). Problemas (`problema.c`) va por otro camino (texto en vivo y
cancelación) y solo cambia el mensaje.

## Comprobado con un modelo falso

En QEMU, un servidor compatible con OpenAI (`guestfwd` a un guion en Python) que contesta lo que se le diga:

| Guion | 544 | 565 |
|---|---|---|
| 1.ª respuesta solo razonamiento, 2.ª una partitura de 8 compases | «La IA no ha contestado: El modelo de lenguaje no ha contestado (mira Ajustes > Inteligencia artificial).» | «Melodía de prueba»: 8 compases en 4/4, tempo 108 (2 peticiones) |
| Las dos respuestas, solo razonamiento | (igual que arriba) | el mensaje nuevo, que explica qué ha pasado; la 2.ª petición lleva 6.000 tokens y la instrucción |

## Archivos

| Archivo | Cambio |
|---|---|
| `src/agent/llm.c`, `src/agent/llm.h` | `llm_chat_texto()` y su mensaje |
| `src/apps/partitura_ia.c`, `src/apps/doc_ia.c`, `src/apps/hoja_ia.c`, `src/apps/oficina.c`, `src/apps/noticias.c`, `src/agent/shell_investiga.c` | la usan |
| `src/apps/problema.c` | el mensaje |
| `tests/test_oficina_369.c`, `tests/stubs_oficina/llm.h` | `llm_chat_texto` en la prueba de Oficina en el anfitrión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make ci` completo, salvo `fault-check pantalla`, que ya fallaba antes.
- Aplicar sobre una copia limpia del 564, `--comprobar` y `--revertir` deja los archivos idénticos.
