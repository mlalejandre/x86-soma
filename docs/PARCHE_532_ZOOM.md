# Parche 532 — Zoom de página y Ctrl+F en el navegador

<!-- SOMA_532_ZOOM -->

Primera parte de «Interfaz del navegador» en `docs/NAVEGADOR_ANALISIS_523.md`.

## Qué cambia

- **Zoom de página, como en Chrome:**
  - Ctrl + y Ctrl − (también con el teclado numérico), Ctrl + rueda, y Ctrl 0 para volver al 100 %.
  - Pasos: 33, 50, 67, 75, 80, 90, 100, 110, 125, 150, 175, 200, 250 y 300 %.
  - El porcentaje sale a la derecha de la línea de estado (resaltado un momento al cambiarlo) y desaparece al 100 %.
  - Se conserva al cambiar de página y si el proceso del motor se relanza.
  - Orden de pruebas: `navegador zoom +|-|0`.
- **Ctrl+F** abre la búsqueda en la página. `/` sigue valiendo.

## Cómo (`src/apps/browser.c`, `src/user/websvc.c`, `src/core/web_r3_abi.h`, `src/agent/shell_apps.c`)

- El núcleo manda la orden nueva `W3C_ZOOM` al motor aislado.
- El motor pone la escala de las unidades absolutas del CSS (`g_wc_zoom`, la misma que ya usaban los documentos para imprimir) y
  recalcula estilos y maquetación. Escalan px, pt, em y rem, la letra por defecto y las imágenes; los % se quedan relativos al
  contenedor, como en Chrome.
- Diferencia con Chrome: las media queries siguen viendo el ancho real de la ventana (Chrome las evalúa con el ancho dividido
  por el zoom).
- El teclado ya daba 31 con Ctrl + y 30 con Ctrl − (los usa la terminal para el tamaño de letra). El navegador los toma como
  zoom.
- Solo en x86_64, porque es donde el motor va en su proceso. En AArch64 las teclas no hacen nada.

## Pruebas

| Prueba | Resultado |
|---|---|
| `zoom.html` en QEMU con `navegador zoom +` ×4 | 175 %: el titular, el texto sin tamaño, el de 14 px y el de 1.5em crecen; la caja de 200 px pasa a 350; la de 50 % sigue a la mitad |
| Teclas en QEMU: Ctrl = ×2, Ctrl −, Ctrl 0 | 110 → 125 % («125 %» en la línea de estado), luego 110 y 100 % (sin indicador) |
| Ctrl+F, escribir «prueba», Intro | se abre «Buscar:» y la línea de estado dice «Texto encontrado» |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, httpd, web, js, navegador, html, css): 55 bien, ninguna falla |
