# Parche 962: las páginas saben dónde está cada cosa y cuándo te desplazas

<!-- SOMA_962_VISTA -->

`cuadro()` en `web_page.c` es el pulso de la página: cada 16 ms como mucho, y solo si algo cambió o la página lo pidió, llama al JavaScript, que
avisa del cambio de tamaño y del desplazamiento, ejecuta los `requestAnimationFrame` y repasa los observadores. Si la página está quieta no
gasta nada.

`wl_caja()` en `web_layout.c` da las medidas: descuenta el desplazamiento de la página y de las cajas de dentro, coloca lo pegajoso donde se
pinta, recorta con los antepasados que esconden lo que sobra y busca el `offsetParent`.

Las consultas de medios se guardaban como un rango de anchuras. Ahora cada regla recuerda su condición y se evalúa al calcular los estilos.

Queda para más adelante el desplazamiento horizontal dentro de una caja.
