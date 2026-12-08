# Parche 598 — Respuestas del modelo sin cortes

<!-- SOMA_598_LLM_SIN_CORTES -->

Las respuestas largas se quedaban a medias o no llegaban: el Programador con un programa grande, o «escribe una historia de
8000 palabras», que se paraba sin entregar nada. El servidor sirve un modelo de 1M de contexto: el límite no era suyo.

## Dónde se cortaba

Había cinco sitios, y cualquiera bastaba:

1. **`max_tokens` de SOMA.** Cada petición llevaba un límite de salida: 8192 tokens (16 384 con Seppia), o el que pidiera cada
   aplicación (respuesta directa del agente 6000, oficina 6000, documentos 3000…). Un modelo que razona gasta buena parte en
   pensar: 8000 palabras no caben en 6000 tokens.
2. **El motor local** (`ia.cpp`), sin límite en la petición, escribía como mucho **1024** tokens.
3. **El plazo era de reloj, no de inactividad.** Las peticiones sin ventana en vivo (agente, Programador, `llm`) no iban en
   streaming y tenían un plazo total (35 s la orden `llm`, 45–120 s el Programador, 5 min la respuesta directa). Al pasar,
   el cliente HTTP devolvía lo recibido como si fuera bueno: un JSON a medias que no se podía leer («no trae texto») o nada.
4. **Si el servidor paraba por su límite** (`finish_reason: length`), nadie lo miraba: se entregaba lo cortado.
5. **En la pantalla**: el panel del agente guardaba 256 líneas (el principio de una respuesta larga se perdía) y la ventana en
   vivo dejaba de actualizarse pasados 4 MB del flujo.

## El cambio

- **Sin límite de salida.** No se manda `max_tokens` (ni `max_completion_tokens` ni `maxOutputTokens`): el modelo escribe hasta
  acabar o llenar su contexto. Lo que piden las aplicaciones ya no recorta. Solo manda el que fije el usuario con
  `llm-limites salida <tokens>` (`0` lo quita). Claude exige uno: se le manda 32 000 y, si el modelo admite menos, se aprende de
  su error («max_tokens: 32000 > 8192…») y se repite con ese.
- **Motor local**: sin límite pedido, hasta llenar el contexto (antes 1024).
- **Todo en streaming** (los servidores; el motor local ya iba por trozos). El plazo es de **inactividad**: se renueva con cada
  trozo, así que mientras el modelo escriba no se corta; como poco 10 minutos sin recibir nada (un contexto enorme tarda en dar el
  primer token). Siempre se puede cancelar. El proceso aislado de red vive lo que dure la respuesta (tope de seguridad, 6 h) y el
  flujo puede ocupar hasta 128 MB.
- **Continuación automática.** Si el modelo para por límite (`length`, `max_tokens`, `MAX_TOKENS`), SOMA le pasa lo que ya
  escribió y le pide que siga exactamente donde lo dejó; se junta todo (hasta 8 veces, o hasta llenar el sitio de quien lo pidió).
  La ventana en vivo enseña lo anterior más lo nuevo.
- **El cliente HTTP dice si cortó** (`wn_resp.corte`: tiempo, tamaño o red), también desde el proceso aislado.
- **Pantalla**: el panel del agente guarda 4096 líneas (y descarta de cuarto en cuarto, no de una en una); la ventana en vivo
  sigue actualizándose hasta 48 MB de flujo, menos a menudo cuanto más grande.

## Para diagnosticar: `llm-cortes`

Cada llamada al modelo deja en la traza (`traza`, `/agent/traza.txt`) el límite enviado (`lim no` = ninguno), por qué paró el
modelo (`fin stop`, `fin length`…), si SOMA cortó (`CORTE tiempo|tamano|red`), si fue en streaming (`sse`) y si era una
continuación (`sigue N`). `llm-cortes` lo explica:

```
Ultima llamada (llm): 45008 ms, 3190 bytes recibidos, 3019 caracteres de respuesta (streaming)
  Que paso: termino por si mismo (fin: stop): respuesta completa.
  Fue la continuacion n. 1 de una respuesta que el modelo dejo a medias.
Ultimas llamadas (...):
  3s llm: 45008 ms, prompt 30 c, respuesta 7893 c | lim no | fin length | sse
  48s llm: 51 ms, prompt 8329 c, respuesta 3019 c | lim no | fin stop | sse | sigue 1
```

Los casos: corte por tiempo, por tamaño o de red (incompleta, culpa del camino), recortada por no caber en el sitio de la
aplicación, el modelo paró por límite incluso tras pedirle que siguiera, terminó por sí mismo, o el servidor no dijo por qué.

Queda un límite propio de una aplicación: el Programador trabaja con programas de hasta 64 KB de código.

## Comprobado

- `tests/prueba_llm_sin_cortes_598.py` (nueva, QEMU) contra un servidor falso: 1500 palabras durante 45 s (más que los 35 s
  de la orden `llm`) y `finish_reason: length`; SOMA pide seguir y llegan las 2000 palabras enteras y en orden, sin `max_tokens`
  en ninguna petición, todas en streaming; `llm-cortes` lo explica (9/9).
- `test_chat_285` (102/102: cuerpos sin límite para los cuatro formatos, Claude 32 000 y el tope aprendido),
  `test_llm_vivo_364` (35/35: motivo de fin en OpenAI, Claude y Gemini), `test_llm_tam_260` (40/40), `test_llm_proto_195`,
  `test_llm_vision_248`, `prueba_seppia_qemu_537` (6/6). `make test-rapido`: 316 grupos; el único fallo era de antes
  (`test_grub_492` no conocía la entrada «Versión anterior» de la 586, que solo sale tras actualizar): arreglada la prueba.
  x86_64 y aarch64 compilan sin avisos. Necesita `make`.
