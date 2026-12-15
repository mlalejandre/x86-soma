# Parche 828: preguntar a SOMA sobre la página

Marca: `SOMA_828_IA`. Lo que tiene SOMA y no tienen Chrome ni Safari sin extensiones: el modelo de lenguaje del sistema, dentro
del navegador. Estaba en el plan como «Preguntar a SOMA» junto a la selección (818).

## Lo que cambia

- **Ctrl+Mayús+A**, o «Preguntar a SOMA sobre la página» en el menú del botón derecho, abre un **panel a la derecha**. La página
  se estrecha para dejarle sitio.
- Arriba hay tres preguntas a mano: **Resumir**, **Puntos clave** y **Explícamelo fácil**. Abajo, una línea para escribir
  cualquier otra.
- SOMA lee el texto que se ve en la página (como mucho 24 KB), con su título y su dirección, y contesta en español y breve.
  Si la respuesta no está en la página, lo dice.
- **Con algo seleccionado**, el botón derecho ofrece «Preguntar a SOMA sobre esto»: abre el panel y pide que se explique lo
  seleccionado.
- Mientras piensa sale «Pensando…». Si el modelo no contesta, sale el motivo (por ejemplo, que falta configurarlo en Ajustes >
  Inteligencia artificial).

## Cómo

- `web_layout.c`: `wl_texto_vis` da todo el texto visible en orden de lectura. Es el mismo recorrido que copiar lo seleccionado
  (818), sin tocar la selección.
- `web_page.c` (`wp_texto`) y el canal (`W3C_TEXTO`).
- `browser.c`:
  - El hilo trabajador saca el texto y lanza un **hilo propio** (`navegador_ia`) que llama a `llm_chat_texto`: ni el escritorio
    ni la página esperan al modelo.
  - Una pregunta a la vez; se guardan las 10 últimas.
  - `browser_ia_modelo` deja poner un modelo falso en las pruebas.

## Pruebas

- `tests/test_ia_828.py` (11 comprobaciones).
- `navegador ia` en QEMU, con un modelo falso: «BIEN: 4 de 4». Comprueba que la página deja sitio, que la pregunta se lanza, que
  el modelo recibe el texto de la página y la pregunta (y su respuesta sale en el panel) y que no se lanzan dos a la vez.
