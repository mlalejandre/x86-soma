# Parche 976: emoji en color y todos los símbolos en las webs

<!-- SOMA_976_EMOJI -->

## Cómo se dibujan

Un emoji son varias capas de un solo color (tablas COLR y CPAL). `web_emoji.inc` busca el dibujo de la serie de códigos (GSUB), pinta las capas con el dibujante de letras de SOMA y guarda el resultado para la próxima vez.

La fuente ocupa 476 KB y los símbolos 167 KB, comprimidos. Se abren la primera vez que hacen falta: una página sin emoji no gasta nada.

Cada emoji sale en color o en negro según diga Unicode: `❤` a secas es negro, `❤️` rojo.

## Licencias

En `docs/FUENTES_976_LICENCIAS.md`. Los dibujos son de Twemoji (CC BY 4.0).

## Qué falta

- Chino, japonés y coreano, y el orden de derecha a izquierda del árabe y el hebreo.
