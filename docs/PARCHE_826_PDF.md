# Parche 826: guardar una página como PDF

Marca: `SOMA_826_PDF`. Cierra el cuarto punto del plan del navegador (formularios, contraseñas, descargas y PDF).

## Lo que cambia

- **Ctrl+P**, o **«Guardar como PDF…»** en el menú del botón derecho, guarda la página que se ve como un PDF en tamaño A4.
- La página se maqueta al ancho del papel (718 px de texto, con márgenes de 1 cm) y se corta en hojas. Caben 60 como mucho.
- El archivo va a **Documentos** (o a `/tmp` sin la unidad de la persona), con el título de la página por nombre y sin pisar
  otro: «Título.pdf», «Título (2).pdf»...
- Lo avisa al terminar: «Guardado como PDF: Título.pdf».
- Al acabar, la página vuelve a su ancho y a donde estaba.

## Cómo

- `web_page.c`: `wp_imprime` maqueta al ancho del papel y pinta el trozo `i` en un búfer.
- Canal: `W3C_IMPRIME`. Los píxeles vuelven por el mismo camino que «Copiar imagen» (blob); el núcleo comprueba que cuadran con
  las medidas (`web_r3_imprime`).
- `browser.c`: `pdf_guarda` (hilo trabajador) pone cada trozo en su hoja con los márgenes y la añade al PDF con `pdfw`, el mismo
  escritor que usa el Procesador de textos.

## Pruebas

- `tests/test_pdf_826.py` (10 comprobaciones).
- `navegador pdf` en QEMU: «BIEN: 5 de 5». Comprueba que se hace, que es un PDF, que una página de unos 2.500 px da tres hojas,
  que la página vuelve a su ancho y que la segunda vez no pisa la primera.

## Lo que no hace todavía

- Las hojas son imágenes: el texto del PDF no se puede seleccionar.
- Las imágenes de la página que aún no se habían cargado (las que estaban lejos de la vista) salen vacías.
- No hay vista previa ni CSS de impresión (`@media print`).
