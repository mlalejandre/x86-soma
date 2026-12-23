# Parche 1004: el navegador ya no se cierra solo en webs con mucho CSS, y se para menos a recoger memoria

<!-- SOMA_1004_CIERRES -->

## Qué falta

- Una web grande tarda todavía unos 200 ms en cada recogida de memoria. Hacerla por trozos pequeños es más trabajo.
- Una etiqueta HTML dentro de un `<svg>` debería cerrarlo, y un `<tr>` suelto fuera de una tabla, perderse.
