# Parche 406 · Primeros pasos: el ratón va bien y hay un icono para volver al asistente

**Hace falta `make`.** Requiere el 405.

```
python3 parche_406_asistente.py
python3 parche_406_asistente.py --comprobar
```

## El puntero iba al revés

El asistente lee el ratón por su cuenta (`mouse_poll`) mientras está en pantalla. El ratón PS/2 y el trackpad Synaptics dan
el movimiento vertical con «arriba» en positivo; el escritorio lo resta (`mouse_y -= m_dy`) y el asistente lo sumaba, así
que el puntero subía al bajar la mano. Ahora lo resta como el escritorio y empieza donde estaba el puntero, no en una
esquina.

Comprobado en QEMU: un movimiento de 150 píxeles hacia abajo mueve el puntero del asistente de y=541 a y=691.

## El icono ASISTENTE

Un icono nuevo en el escritorio, en la columna **Sistema** (junto a Ajustes, debajo de la VPN): una lista con dos pasos
marcados y una estrella. Al tocarlo se abren los primeros pasos, igual que con la orden `primeros_pasos`. Va al final de la
lista de iconos, así que no cambia las posiciones que hayas guardado arrastrándolos.

Por dentro es `APP_PRIMEROS`: un «programa» que no abre ventana; `her_open_app` lo convierte en la petición del asistente.

## Los consejos ya no tapan el asistente

La tarjeta de consejos de la ayuda (294) se pinta encima de todo en cada volcado. Ya no se pintaba sobre la pantalla de
bloqueo (394), pero sí sobre el asistente. Ahora tampoco: `gui_pp_activo` vale 1 mientras el asistente está en pantalla.
`tests/test_ayuda_maquina_294.c` define esa variable, como ya hacía con la del bloqueo.
