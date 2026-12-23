# Parche 1023: el navegador sabe decir qué se puede pulsar en una página (primer paso del modo asistido y del autónomo)

<!-- SOMA_1023_ELEMENTOS -->

Para que el modelo de SOMA maneje el navegador (`docs/NAVEGADOR_MODOS.md`) hace falta decirle, con palabras, qué hay en la pantalla.

## Lo que cambia

- `wp_elementos` (`src/apps/web_elems.inc`) recorre el documento y su maquetación y escribe una línea por cosa: tipo, marcas, punto, tamaño, nombre, valor, destino y opciones.
- A cada candidato se le pregunta a `wl_hit` en su centro, como hace el ratón. Si el clic lo recibiría otra cosa, no sale.
- Entra en los marcos (`iframe`, hasta dos niveles) y en los componentes web.
- El nombre sale de `aria-label`, la etiqueta (`<label>`, también con `for`), el texto, `placeholder`, `alt` o `title`.
- Las marcas dicen si el **formulario entero** lleva contraseña, pago o datos personales: así el botón «Entrar» queda marcado, y no solo el campo.
- `EL_F_GALLETAS`: el botón está en un aviso de cookies. Lo dice el nombre de lo que lo envuelve (OneTrust, Didomi...) o una frase corta que hable de cookies. Un enlace «Política de cookies» no cuenta: está al pie de cualquier página.
- La orden `W3C_ELEMS` lleva la lista del proceso aislado al núcleo.
- En el banco, `build/banco/motor pagina -E`.

## Pruebas

- `tests/web/1023_elementos.html`, con `tests/test_motor_web_959.py`: la página cambia `querySelectorAll` y `getBoundingClientRect` por versiones falsas y la lista no se entera; se pulsa cada punto y se mira quién recibe el clic. También con ASan y UBSan.
- Avisos de cookies de verdad: El Mundo (Didomi), IKEA (dentro de un componente) y Renfe (OneTrust).

## Límites

- 200 cosas por vista.
- Lo dibujado en un `<canvas>` no tiene partes: no sale.
