# Parche 797 — IA: un modelo local que viene puesto y API compatible (Groq, DeepSeek…)

Dos cosas que faltaban para que SOMA tenga IA sin depender de un servidor concreto: **un modelo local en la imagen del pendrive**
y que el proveedor «Local» sirva de verdad para **APIs compatibles con OpenAI en internet** (Groq, DeepSeek, OpenRouter…).

## Por qué

- El modelo local (motor «En SOMA») existía, pero la imagen **no traía ningún `.gguf`**: sin copiar uno a mano no había IA local.
- El proveedor «Local / red local» ya aceptaba una URL `https://…` con clave, pero en modo JSON mandaba
  `"response_format":{"type":"json_object","schema":{…}}`, la gramática de llama.cpp. Las APIs compatibles con OpenAI (Groq,
  DeepSeek) no aceptan `schema` dentro de `json_object` (o lo ignoran) y, sin `json_object`, el agente podía recibir texto en vez de
  JSON. Además la interfaz hablaba solo de «tu red», y ofrecía el lanzador (que no existe para una API de internet).

## Cómo funciona

### API compatible con OpenAI (Groq, DeepSeek…)

Se sigue eligiendo el proveedor **«Local o API»** (`local` en `/etc/llm.conf`). Lo que decide el modo es la dirección:

- **Red local / `localhost`** (`llm_base_is_private`): como siempre, llama.cpp/Ollama/LM Studio, con la gramática del agente y el
  lanzador.
- **Internet (`https://…`, fuera de la red local)**: petición como la de OpenAI — `Authorization: Bearer <clave>`,
  `response_format: {"type":"json_object"}` en modo JSON, `max_tokens` (no `max_completion_tokens`) y sin `temperature`. Se exige
  clave: si falta, se dice («falta la clave de la API de ese proveedor»). En Ajustes desaparecen el campo y los botones del lanzador,
  que son solo del servidor de la red.

Ejemplos. En **Ajustes → Inteligencia artificial → Local o API**:

| Proveedor | Servidor | Modelo (ejemplos) |
|---|---|---|
| Groq | `https://api.groq.com/openai` | `llama-3.3-70b-versatile` (o el que salga en *Ver modelos*) |
| DeepSeek | `https://api.deepseek.com` | `deepseek-chat`, `deepseek-reasoner` |
| OpenRouter | `https://openrouter.ai/api` | el que salga en *Ver modelos* |

La clave se pega en el campo **Clave** y se pulsa *Guardar y probar*. Por Terminal lo mismo con
`llm-config proveedor local`, `llm-config servidor https://api.groq.com/openai`, `llm-config modelo …`, `llm-config clave …`.
*Ver modelos* pide `GET <servidor>/v1/models`, que los tres tienen.

La petición HTTPS va por el cliente TLS de SOMA, con verificación. **Si la fecha del equipo no está puesta, el parche 795 la
rechaza** (`X509_E_NOHORA`): un equipo sin pila o sin hora de red no puede usar APIs de internet hasta arreglar la hora (aviso
RTC o `hora`/NTP). Es el comportamiento buscado.

### Modelo local en la imagen

- `tools/baja_lfm2.py` baja **LFM2.5-350M** (LiquidAI, licencia LFM Open) a `modelos/` con su licencia: Q4_K_M (229 MiB) por
  defecto o `--q8` (379 MiB). Comprueba tamaño y **SHA-256** y se puede cortar y reintentar. El modelo no va en git.
- `construyeimagen.py` copia los `.gguf` de `modelos/` (y su licencia `*-LICENSE.txt`) a la **raíz de MODELOS**, que es donde los
  busca `ia instalar` y el lanzador; los de voz siguen en `MODELOS/voz`. Vale para imagen nueva, actualización y migración
  (`tools/soma_disco.py`), y también para la imagen que publica `--carpeta` (`escribir_imagen` pasa ahora `modelos_proyecto()`;
  antes no lo hacía y los modelos del proyecto solo entraban al grabar a un pendrive).
- En SOMA, la primera vez que se usa **En SOMA** con `lfm2`, se instala solo desde el pendrive en `/modelos` (ya lo hacía
  `llm.c`); o a mano: `ia instalar lfm2`. Ajustes → IA → **En SOMA** → `lfm2` → *Guardar y probar*.
- La imagen del pendrive crece unos 229 MiB. Si no se quiere el modelo dentro, no basta con no bajarlo: la imagen lo copia si está
  en `modelos/`.

## Pruebas

- `tests/test_llm_proto_195.c` (ampliada): con `LLM_LOCAL` y una base pública HTTPS — sin clave se rechaza; con clave y modo JSON
  el cuerpo lleva `response_format: {"type":"json_object"}`, **no** `schema`, `max_tokens`, la indicación de responder en JSON y sin
  `temperature`; la URL es `/v1/chat/completions`; Groq pide `/v1/models`; el nombre sigue siendo `local` y la etiqueta «Local o API».
- `tests/test_soma_disco_267.py` (ampliada): un `.gguf` del equipo acaba en la raíz de MODELOS y su licencia también; un
  `ggml-*.bin` de voz sigue en `MODELOS/voz`.
- `python3 tools/audit.py --strict` tiene que decir `bien`.

A mano (hace falta red): en Ajustes → IA, proveedor **Local o API**, servidor y modelo de Groq o DeepSeek, clave, *Guardar y
probar*; y en Ajustes → IA, **En SOMA** → `lfm2` (o `ia modelos` en la Terminal) con el modelo en el pendrive.

## Lo que no hace

- No guarda las claves de forma distinta: siguen en `/etc/llm.conf` (y el llavero, si hay contraseña).
- No añade proveedor nuevo en el asistente de primeros pasos: «En otro ordenador» ya acepta la URL de una API, y «Un proveedor»
  sigue siendo Claude/OpenAI/Gemini. Para Groq/DeepSeek, Ajustes → IA.
- No descarga modelos desde SOMA: el `.gguf` se baja en el ordenador (`baja_lfm2.py`) y viaja en la imagen o en el pendrive.
