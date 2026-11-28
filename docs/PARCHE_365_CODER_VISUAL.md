# Parche 365: comprobación visual por IA del funcionamiento en el Coder

## Uso

En el Coder, junto a **Generar con IA**, el botón **Comprobación visual IA** la activa o desactiva (se guarda en
`/etc/coder_visual.conf`). Hace falta un modelo con visión (Ajustes › Inteligencia artificial); si el modelo no ve imágenes, se
avisa en el registro y se sigue sin ella.

## Qué hace (cada ronda)

1. Abre el programa recién compilado (si hay otro programa de SOMA abierto, no lo toca y lo dice).
2. Captura su ventana y se la pasa al modelo como **probador**, con el encargo y el tamaño de la ventana. El probador contesta con
   líneas `CLIC x y`, `TECLA texto` (`[INTRO]`, `[ESPACIO]`, `[BORRAR]`, `[TAB]`), `ESPERA ms` y `VERSE …` (lo esperado).
3. SOMA hace la prueba sobre el programa en marcha: los clics son **simulados** (`gui_soma_win_sim_click`: el programa ve el ratón en
   ese punto ~350 ms, pulsado los primeros 120 ms, y el clic) y las teclas van a su cola (`gui_soma_win_push_key`).
4. Captura otra vez, cierra el programa y el modelo, como **juez**, ve las dos capturas con la prueba y lo esperado:
   `VEREDICTO: FUNCIONA` o `VEREDICTO: FALLA` y la lista de problemas.
5. Si falla (o el programa no abre ventana o se cierra durante la prueba), el programador recibe los problemas y la prueba y corrige.
   Se vuelve a probar, hasta **3 rondas**. Una corrección que no compila no se queda.

Todo se anota en el registro del Coder («Comprobación visual 1/3: …») y en `/agent/coder_ultimo.txt`.

## Límites

- Solo programas con ventana (no los de consola, que ya tienen sus pruebas de salida).
- Las flechas y teclas especiales no se simulan aún (solo texto e Intro/Espacio/Borrar/Tab).
- La comprobación cuesta 2 llamadas al modelo por ronda (más la corrección).

## Pruebas

- `tests/test_coder_visual_365.c` (22): planes con viñetas, números y comillas, teclas especiales, recorte de coordenadas y de
  esperas, límite de pasos, veredictos con y sin línea VEREDICTO, «no funciona», y los textos para el modelo.
- El bucle con el programa real se ha compilado; falta verlo en el equipo con un modelo con visión.
