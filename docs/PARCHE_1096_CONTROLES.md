# SOMA_1096_CONTROLES - deslizadores, contadores y desplegables hechos a mano

Muchas webs no usan los controles del navegador, sino los suyos con `role` y `aria-*`.

- **`role=slider` y `role=spinbutton`** salen en la lista con su valor, su minimo y su maximo. `ESCRIBE n 200` los mueve con las flechas: da
  una, mira cuanto ha cambiado y calcula las que faltan. Vale si va al reves, si es vertical y si el paso es otro; se queda en el escalon
  mas cercano. Si el control no dice por donde va, no se da por hecho.
- **`role=combobox` en un `<div>`** se tomaba por un campo de texto. Ahora es un boton que abre su lista.
- **Lo que despliega algo** dice si esta abierto o cerrado (`aria-expanded`).
- **Lo escrito en un editor** (`contenteditable`) se ve en la lista.

Probado en el banco con `tests/web/encargos/controles.html`, que lleva ademas componentes con sombra (tambien cerrada), una lista que se dibuja al
desplazarla, un `<dialog>` y "Cargar mas": eso ya funcionaba.
