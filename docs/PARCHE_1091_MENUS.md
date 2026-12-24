# SOMA_1091_MENUS - menus al pasar el raton, lo que queda a los lados y lo que solo escucha el clic

Los pendientes del 1090.

- **Menus que se abren con el raton encima.** El motor mira si dentro hay enlaces escondidos y si pasar el raton los cambia: por CSS
  (`:hover`) o por JavaScript (`mouseenter`, `mouseover` y sus `pointer*`). El modelo ve "(PASA para abrirlo)" y usa `PASA n`. Pasar el
  raton es mirar: no pregunta en ningun modo.
- **Lo que queda a los lados.** `DERECHA` e `IZQUIERDA` mueven la fila que se desliza y, si no da mas, la pagina. Se dice cuando hay mas.
- **Lo que solo escucha el clic.** Un `<div>` con `addEventListener("click")` u `onclick = f` (asi lo marca React) sale en la lista
  aunque no lo diga con el cursor. No cuenta si ocupa mas de un tercio de lo que se ve ni si envuelve mas de dos cosas que ya se pulsan.
  `wjs_oye` solo mira lo guardado: no corre nada de la pagina.
- El nombre de una cosa ya no incluye el texto de un submenu cerrado.

## Lo que queda

- Con los clics repartidos desde la raiz (`document.addEventListener`) sin nada en el elemento, sigue sin saberse que se pulsa.
