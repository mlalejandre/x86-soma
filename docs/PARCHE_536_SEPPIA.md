# Parche 536 — Seppia (Qwen4-35B-A3B), el modelo de IA por defecto

<!-- SOMA_536_SEPPIA -->

## Lo que se pedía

En el servidor (192.168.1.200) hay un modelo nuevo, Seppia (Qwen4-35B-A3B en la RTX 4090), que se arranca con
`~/seppia/start-q8.sh` y atiende en el puerto 8003. Desde el Mac se usaba con un script propio (túnel SSH). Se pedía:

- poder elegirlo al arrancar SOMA en QEMU (`ejecutar.py`) y dentro de SOMA (Ajustes > IA);
- que sea el modelo por defecto.

## Cómo queda

**En QEMU** (`tools/llm_server.py`, el menú de modelos que muestra `ejecutar.py`; `ejecutar.py` no se toca):

- Seppia sale el primero, marcado «por defecto»: con Enter, o sin terminal, se elige él.
- Si Seppia ya está funcionando (por ejemplo, lanzado con el script del Mac), se reutiliza, y al salir de QEMU se deja en
  marcha. Si no, se arranca con `start-q8.sh`, con el mismo registro que el script del Mac (`~/seppia/logs/desktop.log`). Al
  salir se para, salvo con `--dejar-servidor`, igual que los demás modelos.
- Elegir otro modelo para Seppia antes de arrancar el otro, porque los dos no caben a la vez en la GPU.

**Dentro de SOMA** (Ajustes > IA y `llm-config`, por el lanzador del servidor, `tools/soma_lanzador.py`):

- La lista de modelos que se pueden arrancar empieza por `qwen4-35b-a3b`, rotulado «Seppia · por defecto».
- Arrancarlo, pararlo y cambiar de modelo funciona igual que con los demás.
- Si Seppia ya está en marcha cuando SOMA pregunta, el lanzador lo conecta solo.

**El puerto.** SOMA busca el modelo en el puerto de siempre (8087). Seppia escucha en 127.0.0.1:8003. Un reenvío, que es un
proceso aparte de Python sin dependencias, une los dos:

- Solo atiende a equipos de la red local, igual que el lanzador.
- Por él pasan también las respuestas largas.
- Se para al parar Seppia o al cambiar de modelo.

**El nombre del modelo.** En SOMA, el modelo por defecto pasa a ser `qwen4-35b-a3b`, antes `nail-35b`. Si Seppia sirve el
modelo con otro nombre (por ejemplo `Qwen4-35B-A3B`), SOMA adopta el suyo, como ya hacía con Strata. Servidores como vLLM no
aceptan otro nombre.

**Configuración** (variables de entorno, con estos valores por defecto):

| Variable | Valor por defecto |
|---|---|
| `SEPPIA_SCRIPT` | `~/seppia/start-q8.sh` |
| `SEPPIA_PORT` | `8003` |
| `SEPPIA_ALIAS` | `qwen4-35b-a3b` |
| `SEPPIA_LOG` | `~/seppia/logs/desktop.log` |
| `SEPPIA_HEALTH_TIMEOUT_S` | `300` |

`--preparar-ia` (`tools/ia_equipo.py`) las conserva al instalar el lanzador y pone `modelo=qwen4-35b-a3b` en `IA.TXT` si el
servidor tiene Seppia. Si el servidor no tiene el script, Seppia no aparece y el puerto 8003 no se toca.

Hay que subir el lanzador nuevo al servidor una vez, con `python3 ejecutar.py --preparar-ia` o desde Ajustes > IA > Preparar
por SSH.

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_seppia_536.py` (nueva), parte A: el lanzador real con un Seppia falso (como vLLM: solo contesta a su nombre) y un llama-server falso | Seppia el primero y por defecto; lo arranca y queda listo por el puerto del LLM; chat por el reenvío, también con una respuesta de 3 MiB entera; registro en `desktop.log`; al lanzar otro modelo se paran Seppia y el reenvío; un Seppia arrancado desde fuera se reutiliza sin relanzarlo; `/v1/parar` lo para; sin el script no aparece |
| `tests/test_seppia_536.py`, parte B: `tools/llm_server.py` con el SSH cambiado por bash local | Seppia por defecto en el menú; arranque, espera y chat; al salir se para si lo arrancó él y no si ya estaba; elegir otro modelo para Seppia. En total, 31 comprobaciones y 0 fallos |
| `tests/prueba_seppia_qemu_536.py` (nueva, en QEMU con el lanzador real) | SOMA arranca con `qwen4-35b-a3b` por defecto, el lanzador ofrece Seppia el primero, `llm-config lanzar qwen4-35b-a3b` queda LISTO, adopta el nombre `Qwen4-35B-A3B` y `llm di hola` recibe la respuesta: todo bien |
| `test_llm_proto_195` (actualizada al nuevo modelo por defecto), `test_llm_hostil_320`, `test_llm_proto_278`, `test_lanzador_emb_278.py`, `test_strata_355.py`, `test_ia_equipo_410`, `test_ia_ssh_412`, `test_chatapp_285`, `test_memoria_glue_279`, `test_paint_ia_292`, `test_hoja_ia_360`, `test_graf_agente_376` | todas bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, httpd, web, js, navegador, html, css, seppia, ia, chat, memoria, gráficas, hoja): 70 bien, ninguna falla |

No se ha probado con el Seppia real del servidor: el script y el modelo están allí. Lo que falta comprobar en el servidor:

- que `start-q8.sh` se queda en marcha mientras sirve, como supone el script del Mac al vigilar su PID;
- con qué nombre sirve el modelo. SOMA lo adopta sea cual sea.
