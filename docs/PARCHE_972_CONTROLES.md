# Parche 972: los formularios se comportan como en cualquier navegador

<!-- SOMA_972_CONTROLES -->

## Qué se ha hecho

- **Validez.** `web_valida.inc` calcula los diez motivos de `ValidityState`. De ahí salen `checkValidity`, `reportValidity`, `setCustomValidity`, `:valid`, `:invalid`, `:user-invalid`, `:in-range`... y el envío, que no sigue si algo no vale (salvo `novalidate`).
- **Estados.** Antes `:valid` y `:required` valían para todo, y `:invalid`, `:active`, `:target` y `:placeholder-shown` no valían nunca. Con ellas funcionan las etiquetas flotantes y los botones que se hunden al pulsar. Solo se recalculan los estilos si alguna regla depende de lo que ha cambiado.
- **Áreas de texto.** `web_campo.inc` parte el texto en líneas al ancho del campo. Lo usan el dibujo, el clic, las flechas, Inicio y Fin.
- **Clic.** Una casilla cambia antes de avisar y vuelve atrás si la página lo anula. Una etiqueta lanza su propio clic en el control. Lo deshabilitado no recibe clics, tampoco por su `<fieldset>`.
- **Selección en campos.** `selectionStart`, `selectionEnd` y `setSelectionRange` dicen la verdad, en unidades UTF-16 (antes `setSelectionRange` no hacía nada y los campos con formato, como tarjetas o teléfonos, perdían el cursor).
- **`form="id"`**: campos fuera del formulario que le pertenecen.

## El fallo de memoria

Los `Range` que crea un script se apuntan en una lista para mantenerlos al día. Al cerrar la página no se borraban de ella: el siguiente documento escribía en su memoria. Venía del 969. Ahora `wjs_free` y `wd_free` quitan los suyos.

## Qué falta

- Calendario, selector de color y sugerencias al pulsar, y el aviso en un globo junto al campo (hoy sale en la barra de estado).
