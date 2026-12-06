# Parche 537 — Seppia con 1M de contexto

<!-- SOMA_537_SEPPIA_1M -->

## Lo que se pedía

El autor cambió el lanzador de Seppia del Mac a una configuración definitiva, y SOMA tenía que usar la misma.

- **Programa:** `~/seppia/v0.5.0/bin/seppia serve`, con el modelo
  `~/models/Qwen4-35B-A3B/UD-IQ4_XS/UD-IQ4_XS/Qwen4-35B-A3B-UD-IQ4_XS-00001-of-00002.gguf`.
- **Contexto:** 1 048 576 tokens (`--ctx 1048576`).
- **Componentes:**
  - borrador DFlash2 (`--drafter dflash2 --drafter-path …/DFlash2`);
  - `--quant kv=seal3,draft=int8,vision=bf16`;
  - visión `mmproj-BF16.gguf`;
  - `--embed-host`.
- **Muestreo:** `--temperature 1.0 --top-p 0.95`.
- **Dónde escucha:** en 127.0.0.1:8006.
- **GPU:** la RTX 4090 por su UUID (`CUDA_VISIBLE_DEVICES=GPU-66df…`, `CUDA_DEVICE_ORDER=PCI_BUS_ID`).
- **Registro:** `~/seppia/logs/desktop-1m-seal3.log`.
- **Lo que debe saber quien lo usa** (de la tabla de parámetros del autor):

  | Parámetro | Valor |
  |---|---|
  | Model ID | `qwen4-35b-a3b` |
  | Context Length | 1 048 576 |
  | Salida máxima recomendada | 16 384 tokens |
  | Temperature | 1.0 |
  | Top P | 0.95 |
  | Imágenes | sí |
- **Comprobaciones antes de arrancar:**
  - no arranca si hay varias instancias en marcha;
  - reutiliza la que ya esté en marcha con esta misma configuración;
  - no toca una con otra configuración;
  - exige 22 528 MiB de VRAM libre.

## El arreglo

**En el servidor** (`tools/soma_lanzador.py`; `tools/llm_server.py`, para QEMU, usa la misma configuración importándola):

- La orden (`seppia_args`) y la firma de la configuración (`seppia_firma`, los mismos pares que `has_arg` del lanzador del Mac)
  salen de un solo sitio. Todo se puede cambiar con variables de entorno:

  | Variable | Para qué |
  |---|---|
  | `SEPPIA_BIN` | el programa `seppia` |
  | `SEPPIA_ROOT` | la carpeta del modelo |
  | `SEPPIA_MODEL` | el archivo del modelo |
  | `SEPPIA_VISION` | el archivo de visión |
  | `SEPPIA_DRAFTER` | la carpeta del borrador DFlash2 |
  | `SEPPIA_QUANT` | la cuantización |
  | `SEPPIA_CTX` | el contexto |
  | `SEPPIA_GPU` | la GPU |
  | `SEPPIA_VRAM_MIB` | la VRAM libre que se exige |
  | `SEPPIA_PORT` | el puerto (8006) |
  | `SEPPIA_LOG` | el registro |
  | `SEPPIA_EXTRA_ARGS` | argumentos de más |

  `--preparar-ia` las conserva.
- **Al elegir Seppia:**
  - **Varios `seppia` en marcha:** error, igual que el lanzador del Mac.
  - **Uno con esta configuración:** se reutiliza y solo se pone el reenvío 8087 → 8006.
  - **Uno con otra configuración:** no se toca y se dice («detenlo antes»).
  - **Ninguno:** se para lo que hubiera en el puerto del LLM, se mira la VRAM libre con `nvidia-smi` y se arranca en su GPU.
- Seppia aparece en la lista si existen el programa y el modelo, con `"contexto": 1048576`.
- Elegir otro modelo para todos los `seppia`, por la VRAM.
- La espera de arranque sube a 600 s, tanto en `ejecutar.py` como en *Ajustes → IA* y en `llm-config lanzar`.

**En SOMA** (`src/agent/llm.c`, `llm_limites.inc` y `llm_limites_shell.inc`; los archivos protegidos se tocan con permiso del autor):

- **Tamaños automáticos.** Mientras el usuario no fije los suyos, SOMA usa el contexto que anuncia el servidor en `/v1/models`:
  - busca `max_model_len`, `context_length`, `n_ctx`, etc.;
  - si el servidor no lo dice, usa el conocido de Seppia (`qwen4-35b-a3b`: 1 048 576 tokens).
- **Salida.** La recomendada del modelo: Seppia, 16 384 tokens. Si no se conoce, la de siempre (8192).
- **Muestreo.** Las peticiones a Seppia llevan `"temperature":1.0,"top_p":0.95`, los valores que recomienda, en `llm_proto.c`.
  A los demás modelos se les sigue mandando lo de siempre (0.2 o 0.3 y sin `top_p`).
- **Imágenes.** Seppia sale con visión en la lista y SOMA le manda capturas y fotos como a los demás modelos con visión.
- **Cuándo se aplica.** Al adoptar el modelo y al arrancarlo por el lanzador. No se guarda: al cambiar de modelo se vuelve a
  decidir.
- **Lo que manda el usuario.** Gana lo que se fije con `llm-limites contexto|salida|como-antes`. `llm-limites auto` vuelve a lo
  automático, y `llm-limites` dice si son «automáticos».
- **Con 1M:**
  - el agente puede mandar unos 3 MB de prompt y ve hasta 128 KB de cada orden;
  - la petición HTTP se reserva a medida;
  - si no hay memoria, se vuelve a los tamaños de siempre.

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_seppia_537.py` (antes `_536`, rehecha), parte A: el lanzador real con un `seppia` falso que se arranca como el de verdad | Seppia el primero, por defecto y con 1M; la orden exacta (`--ctx 1048576`, Seal3, DFlash2, `--embed-host`, `--drafter-path`, la GPU y `PCI_BUS_ID`); listo por el reenvío; chat, también de 3 MiB; registro `desktop-1m-seal3.log`; `/v1/models` anuncia 1048576; otro modelo lo para; reutiliza el arrancado desde fuera con la misma configuración; con otra configuración, error y no lo toca; sin VRAM (8000 MiB), no arranca; `/v1/parar` |
| `tests/test_seppia_537.py`, parte B: `tools/llm_server.py` (QEMU) | lo mismo por la orden de shell que va por SSH: la orden de 1M, reutilizar, no tocar otra configuración, la VRAM y parar al salir solo si lo arrancó él. En total, 39 comprobaciones y 0 fallos |
| `tests/prueba_seppia_qemu_537.py` (QEMU con el lanzador real; el Seppia falso rechaza otro muestreo) | Seppia por defecto, el primero, LISTO, adopta `Qwen4-35B-A3B`, responde (luego SOMA manda temperature 1.0 y top_p 0.95) y `llm-limites` enseña «automáticos», 1048576 tokens y salida de 16384: todo bien |
| `test_llm_proto_195` | 54 comprobaciones, 0 fallos (2 nuevas: el muestreo de Seppia y el de otro modelo) |
| `test_llm_tam_260` (en `pruebas-lcm`) | 39 comprobaciones, 0 fallos. Las nuevas: el contexto que se lee de `/v1/models` (`max_model_len`, `n_ctx_train`) o el conocido de Seppia, la salida recomendada, que lo automático no se guarda, que lo fijado a mano manda, `llm-limites auto` y `como-antes` |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, httpd, web, js, navegador, html, css, seppia, ia, chat, memoria, gráficas, hoja): 70 bien, ninguna falla |

No se ha probado con el Seppia real del servidor.
