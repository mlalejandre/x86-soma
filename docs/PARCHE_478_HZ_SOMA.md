# Parche 478 · Horizonte (H09): SOMA visible y discreta

La barra dice qué hace SOMA, con un icono, **sin abrir nada, sin quitar el foco y sin sonidos nuevos**:

| Lo que pasa | La barra |
|---|---|
| Nada | (o) **SOMA** libre |
| Escribes o dictas en el orbe | (o) **SOMA** 🎙 te escucha |
| Una misión en marcha | (o) **SOMA** [icono de la fase] buscando / pensando / escribiendo / con una orden / con un documento / programando… (la fase real de la barra de fases del orbe; si no hay, «trabajando») |
| Sale la respuesta en el orbe | (o) **SOMA** 🔈 respondiendo |
| La lee en voz alta | (o) **SOMA** 🔈 leyendo en voz alta |
| Terminó mientras trabajabas en otra ventana | (o) **SOMA** ✓ respuesta lista (en verde) y el orbe pequeño da **un** pulso |
| Has pedido parar | (o) **SOMA** ■ parando… (hasta que la misión se detiene) |

Los iconos son los vectoriales de siempre (los de la barra de fases del orbe y los del sistema), no imágenes. El sitio del texto
es fijo: las fichas de la barra no se mueven cuando cambia el estado. Si la barra no tiene sitio para el texto, queda el orbe
con un punto del color del estado.

- **Clic en SOMA**: lo de antes (sin ventanas, el orbe; con ventanas, la conversación). Quita «respuesta lista».
- **Clic derecho en SOMA**: «Parar a SOMA» (si trabaja o lee) y «Ver la conversación». Parar usa la vía de Esc
  (`her_stop_escape`); no se deshace lo ya hecho. Tras parar a mano no sale «respuesta lista».
- **Todo lo abierto** (474) ya tenía la fila de SOMA con Parar; ahora también dice «parando…».
- Las órbitas del orbe mínimo (469) ya usaban `her_state()`: siguen igual.
- Con la pantalla bloqueada no se ve nada de esto (la barra no se dibuja).

**No implementado: «sin configurar».** La configuración por defecto ya es un servidor válido (`192.168.1.200:8087`); no hay una
fuente fiable que distinga «sin configurar» de «servidor apagado» sin preguntar a la red, y el diseño pide no inventar estados.

Fuentes (sin tocar el agente, sus permisos ni el LCM): el hilo de la misión y su fin (`gui_agente.c`), la respuesta que se va
revelando en el orbe (`gui_vortice.c`), el dictado (`gui_voz.c`), la lectura en voz alta y la barra de fases (`gui_prompter.c`).
Solo se repinta la barra, como mucho cada 100 ms, y solo si cambia algo.

## Modelo falso para las pruebas

`tools/hz_llm_falso.py` (nuevo): un servidor compatible con `/v1/chat/completions` (con y sin `stream`) que responde despacio.
```
python3 tools/hz_llm_falso.py 18087 8
```
Y en SOMA (QEMU): `llm-config servidor 10.0.2.2:18087` y `llm-config modelo falso`.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui_horizonte.c` | Estado de SOMA en la barra, pulso, menú del clic derecho, «parando…». |
| `src/ui/gui.c` | Cada vuelta del bucle, si cambia el estado, se repinta la barra. |
| `tools/hz_llm_falso.py` (nuevo) | Modelo falso. |
| `tools/hz_recorrido.py` | Escenario `soma`. |

## Pruebas

| Prueba | Resultado |
|---|---|
| QEMU con el modelo falso: escribir en el orbe → «te escucha»; Intro → «pensando» (con su icono) → «respondiendo» → «libre» | PASS |
| QEMU: misión en marcha, se abre la Calculadora y se escribe «12345» mientras termina: «respuesta lista», el foco sigue en la Calculadora, ninguna tecla perdida | PASS |
| QEMU: clic derecho en SOMA con una misión: «Parar a SOMA» la detiene; sin misión, solo «Ver la conversación» | PASS |
| Escenario `soma` y el resto de `make hz-check` | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

NO EJECUTADA: con un modelo real; sin red a mitad de una misión; error del modelo (el estado sale del hilo de la misión, que
termina igual en esos casos, pero no se ha visto); bloqueo con una misión en curso.

## Cómo se quita

`python3 parche_478_hz_soma.py --revertir` y `make`.
