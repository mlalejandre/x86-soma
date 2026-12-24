# Parche 1037: pantalla completa en el navegador

<!-- SOMA_1037_COMPLETA -->

## Qué hace

- **El botón de la web.** La página pide la pantalla con un clic de la persona y el elemento pasa a ocuparla, por encima de todo lo demás. Vale también para un reproductor metido en un marco, si la web de fuera lo deja (`allowfullscreen`).
- **El botón de SOMA.** Los vídeos que usan los mandos del navegador tienen el suyo, a la derecha de la barra.
- **F11.** La página entera, sin pestañas ni barras.

Se sale con Esc, con F11 o cuando lo quita la página. Los tres primeros segundos hay un aviso arriba que lo recuerda. El puntero se esconde si lleva 3 segundos quieto.

Una página no puede ponerse a pantalla completa por su cuenta: hace falta un clic o una tecla de la persona en los últimos 5 segundos.

## Cómo va

El motor le pone al elemento lo que dice la norma (fijo, del tamaño de la ventana, sin márgenes ni transformaciones) y lo coloca en la capa de los diálogos. La ventana ve que la página lo quiere y el escritorio deja de dibujarse hasta que acabe, como ya hacían Consolas y Media. La página se entera (`fullscreenchange`) cuando la ventana ya tiene su tamaño nuevo.

Si SOMA tiene que pedir permiso en modo autónomo o la página pide un archivo, se vuelve a la ventana.

## Comprobado

- `tests/web/1037/completa.html`, en el banco: 17 casos con clics de verdad, entre ellos el marco, pedirlo sin gesto y que el elemento se quite del documento.
- En QEMU: un vídeo con su propio botón, otro con los mandos de SOMA y F11, a 1920x1080, ir y volver.

## Límites

- `navigationUI` y la salida a otra pantalla no se miran.
- Probado con páginas de prueba. No está probado con YouTube, que desde aquí pide demostrar que se es una persona.
