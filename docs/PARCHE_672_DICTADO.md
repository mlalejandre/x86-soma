# Parche 672 — Dictar órdenes en la Terminal

<!-- SOMA_672_DICTADO -->

El dictado de todo el sistema (mantener **Alt** y hablar, 245) ya escribía en la Terminal, pero tal cual lo devuelve whisper:
«Cat acta punto txt.» no es una orden. Ahora, si la Terminal tiene el foco, lo dictado se convierte en una línea de orden
(`tc_dictado`, `terminal_core.c`):

| Se dice | Queda |
|---|---|
| «Cat acta punto txt.» | `cat acta.txt` |
| «Listar guion R» | `listar -r` |
| «cd Documentos barra clase» | `cd Documentos/clase` |
| «Lista los archivos de Documentos.» | `lista los archivos de Documentos` (una frase: va a SOMA) |
| «borra notas punto txt, intro» | `borra notas.txt` **y se envía** |

- «punto» solo se pega si lo que sigue es una extensión conocida («el punto de la reunión» se queda igual).
- La primera letra va en minúscula (whisper pone mayúscula) y se quitan el punto final y las comas del dictado.
- Por defecto **no se envía**: se escribe en la línea para verla y corregirla; Intro la envía. Si al final se dice «intro»,
  «enter», «envíalo» o «ejecútalo», se envía sola. Decir solo «intro» envía lo que ya hay escrito. Las tres primeras veces la
  pastilla del dictado lo recuerda.
- Con python en marcha en la Terminal, lo dictado entra tal cual (como antes).
- `help` lo cuenta. Para probar sin micrófono: `escritorio dictado texto <frase>`.

Pruebas: `tests/test_terminal_672.c`.
