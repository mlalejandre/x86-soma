# Parche 364: respuestas en tiempo real y razonamiento visible en la aplicación SOMA

## Lo que ve la persona

- En **Solo LLM**, la respuesta se va escribiendo en pantalla mientras el modelo la genera, ya maquetada (Markdown, fórmulas,
  tablas, código). Al terminar no hay animación de «desvelar»: ya se ha leído.
- La caja **Pensando… / Escribiendo…** tiene a la derecha **Ver razonamiento** (o «Ver qué piensa»): un clic despliega el
  razonamiento del modelo mientras llega (se ve lo último; hasta ~260 px) y otro clic lo pliega. La elección se recuerda.
- En **modo Agente**, el mismo clic enseña el `thought` de cada paso del agente, debajo de las fases.
- Cada respuesta que traía razonamiento lleva un botón **Razonamiento · N s** que lo despliega entero.
- Si el modelo no da razonamiento, al desplegar se dice («no todos lo hacen»).

## Proveedores

| Proveedor | Cómo se pide | Texto | Razonamiento |
|---|---|---|---|
| En SOMA (motor local) | texto parcial del motor (`ia_orden_cb`) | sí | `<think>…</think>` |
| Servidor local (llama-server, LM Studio, Ollama) | `"stream":true`, SSE | `delta.content` | `delta.reasoning_content` / `delta.reasoning` / `<think>` |
| ChatGPT | `"stream":true`, SSE | `delta.content` | (OpenAI no lo da en chat) |
| Claude | `"stream":true`, SSE | `text_delta` | `thinking_delta` (si el modelo piensa) |
| Gemini | `:streamGenerateContent?alt=sse` | partes | partes con `"thought": true` |

Si un servidor contesta sin streaming (JSON normal), se lee como siempre. Los errores que llegan dentro del streaming se
muestran como error de la respuesta.

## Por dentro

- `src/agent/llm_vivo.c` (sin dependencias, probado en el anfitrión): lee la respuesta en bruto con cabeceras HTTP, quita el
  *chunked* aunque esté cortado en cualquier byte, separa los eventos SSE y saca texto y razonamiento de cada formato.
- `llm_vivo_pon(&v)` (llm.h): el hilo que llama registra su `struct llm_vivo`; `llm_chat_hist` la rellena.
- `netsvc` (ring 3) publica en su página de salida dónde va lo recibido (`SBX_PROG_SEQ/LEN/VA`; secuencia impar mientras cambia el
  búfer). `sbx_run_caps_prog` llama cada ~30 ms a quien espera; `sbx_progreso` + `sbx_lee_monton` copian solo los bytes nuevos.
  Lo que se lee así **solo se enseña**: la respuesta que cuenta es la final, validada como siempre.
- Con streaming se pide `Accept-Encoding: identity` (sin gzip) y `Accept: text/event-stream`.
- `ia_orden_cb`: el motor local avisa cada ~40 ms con el texto que lleva.
- La ventana (`chat.c`) maqueta una copia como mucho cada ~90 ms.

## Pruebas

- `tests/test_llm_vivo_364.c` (26): chunked con trozos de 1 a 63 bytes cortado en cualquier punto (siempre un prefijo correcto),
  OpenAI con razonamiento y `\u` con sustitutos, `<think>` completo y a medias, Claude, Gemini con pensamiento, JSON normal,
  errores, `"stream":true` y búferes pequeños.
- `tests/test_chatapp_285.c` (+19): la ventana real pintada en memoria mientras el modelo de prueba suelta razonamiento y texto
  (capturas 20–28): el texto crece, el clic despliega y pliega, el razonamiento queda en el mensaje y el agente enseña sus pasos.
- Falta probarlo contra servidores reales y en el equipo (no hay red ni QEMU en el entorno donde se hizo).
