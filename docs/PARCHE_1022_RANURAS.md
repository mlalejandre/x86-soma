# Parche 1022: los botones de las webs hechas con componentes responden también al pulsar su texto

<!-- SOMA_1022_RANURAS -->

Un componente web guarda su botón en la sombra y deja que quien lo usa ponga el texto: `<mi-boton>Aceptar</mi-boton>` se ve como `<button><slot></slot></button>` con «Aceptar» dentro.

## Por qué fallaba

- Al pulsar sobre «Aceptar», el motor buscaba qué había alrededor subiendo por el documento. Ahí el padre del texto es `<mi-boton>`, no el `<button>`: ni el botón se enteraba, ni se seguía el enlace, ni se enviaba el formulario.
- Pulsando en el borde del botón sí iba, porque ahí no hay texto.

## Lo que cambia

- `wc_padre` (`src/apps/web_css.c`) da el padre en lo que se ve: el de algo metido en una ranura es su `<slot>`.
- Lo usan `wl_hit` (el elemento de un texto y el enlace que lo envuelve), el ratón, `focusable`, `activate_node` y la forma del puntero.
- `elementFromPoint` sigue contestando el componente, como Chrome.

## Pruebas

- `tests/web/1022_ranuras.html`: texto suelto, elemento metido, enlace, foco, ranura con nombre y envío. Mismo resultado en Chrome.

## Qué falta

- `document.activeElement` da el elemento de dentro de la sombra; Chrome da el componente.
- `:hover` y `:active` de un botón de dentro no se encienden al pasar por encima de un elemento metido en su ranura (con texto suelto, sí).
