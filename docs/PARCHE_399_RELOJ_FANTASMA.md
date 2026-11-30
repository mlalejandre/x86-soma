# Parche 399 · Arreglo: la hora que parpadeaba abajo a la izquierda

**Hace falta `make`.** Requiere el 398.

```
python3 parche_399_reloj_fantasma.py
python3 parche_399_reloj_fantasma.py --comprobar
```

## Qué pasaba

De vez en cuando, durante unos milisegundos, aparecía abajo a la izquierda un rectángulo oscuro con la hora (`HH:MM:SS`) y,
en el T480s, «Batería N %» al lado.

En el bucle del escritorio (`src/ui/gui.c`) quedaba el código de la antigua barra inferior (`SOMA_SYSTEM_BAR_H`, 44 px). Esa
barra ya no se dibuja, pero cada segundo ese código seguía pintando la hora en x=140 y la batería en x=270, a 30 px del
borde de abajo, directamente en la imagen que se estaba componiendo. El fotograma siguiente lo tapaba, así que solo se veía
cuando se presentaba la pantalla entre medias. Por eso aparecía «a veces» y tan poco tiempo.

## Qué cambia

Se quita ese pintado. La hora y la batería siguen donde se ven hoy: el cuadro de estado del escritorio (`hst_dibujar`, en
`src/ui/gui_iconos.c`). Además, el escritorio deja de hacer cada segundo un pintado y una lectura de la batería que no
servían para nada.
