# Parche 402 · Primeros pasos: la inteligencia artificial

**Hace falta `make`.** Requiere el 401.

```
python3 parche_402_primeros_ia.py
python3 parche_402_primeros_ia.py --comprobar
```

## Qué añade

Un paso al asistente, después de **Contraseña** (si pones contraseña, la clave de la IA ya se guarda cifrada en el llavero)
y antes del resumen.

1. **¿Dónde está el modelo?** Tres tarjetas (flechas o Tab e Intro, o clic):
   - **En este equipo** (`LLM_SOMA`, el motor local en ring 3): lista los `.gguf` de `/modelos`. Si no hay, lo dice y deja
     elegir otra opción.
   - **En mi red local** (`LLM_LOCAL`): se escribe la dirección del servidor (`192.168.1.200:8087`; vale `http://` o
     `https://`).
   - **Un proveedor**: Claude, OpenAI o Gemini (Tab o flechas para elegir) y la clave de la API, con puntos. Avisa de que
     lo que preguntes irá a sus servidores.
2. **El modelo**: la lista que devuelve ese sitio (`llm_list_models`), con la actual marcada. Flechas e Intro, o clic. Si
   un servidor no da la lista, se prueba con el modelo que ya tenga puesto.
3. **La prueba**: la misma de Ajustes > IA («Responde únicamente con estas tres palabras: SOMA TEST OK»). «Funciona
   (responde en N ms)» o «No funciona: <motivo>».

Esc vuelve una fase atrás dentro del paso; en la primera fase sale del asistente como siempre. El botón de abajo dice
«Saltar» hasta que la prueba funciona, y entonces «Siguiente».

Cada fase guarda en `/etc/llm.conf` con `llm_conf_save`, igual que Ajustes > IA. Al funcionar se recarga la configuración
(`llm_conf_recarga`). La lista y la prueba van en un hilo (`primeros_ia`), así que la pantalla sigue respondiendo y se
repinta cada medio segundo mientras espera. La clave escrita se borra de la memoria del asistente en cuanto pasa a la
configuración y al cerrar.

El resumen añade la fila **IA** (proveedor y modelo; en ámbar «(sin probar)» si no se probó con éxito).

## Pruebas

- `tests/test_primeros_402.c`: el orden de los pasos, partir la lista de modelos (`\r`, espacios, líneas vacías, máximo),
  la ventana de la lista que sigue a la selección y que las tres tarjetas caben sin pisarse de 640x480 a 3840x2160.
- En QEMU, contra un servidor falso compatible con OpenAI en el anfitrión (`10.0.2.2:8087`): «En mi red local», la
  dirección, la lista de 3 modelos, se elige `llama-3.1-8b`, el servidor recibe la prueba con ese modelo, «Funciona
  (responde en 44 ms)» y el resumen dice «Local / red local · llama-3.1-8b».
- Con un proveedor de verdad (Claude, OpenAI, Gemini) hace falta una clave: queda para probarlo tú.
