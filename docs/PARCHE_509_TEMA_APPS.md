# Parche 509 · El tema claro en todas las aplicaciones

Petición del propietario: «Con el modo claro, el maquetador, la hoja de cálculo, el navegador, YouTube, Imágenes, Música y vídeo,
Cámara, el videojuego, Partituras, Captura de pantalla, Wikipedia y el lector de PDF permanecen en modo oscuro, y al usarlos se
puede oscurecer también la barra si se pasa el ratón por encima. Corrige el bug.»

## Qué pasaba

- El 502 dejó fuera del tema claro a las aplicaciones «de contenido», para que una foto o una página no cambiasen de color. Pero se
  quedaba oscuro todo, también sus barras, menús y botones.
- **La barra.** Al pasar el ratón, la barra se repinta sola (para resaltar lo que hay debajo), en medio del dibujo de la
  aplicación activa y con el estado de color de esa aplicación. Con una de las de arriba delante, salía con los colores oscuros y
  se quedaba así guardada.

## Qué cambia

- **Todas siguen el tema** (menos los programas SOMA, que pintan lo suyo): barras de herramientas, menús, paneles, botones y
  pies.
- **Lo que es contenido se ve igual con los dos temas:**
  - la cuadrícula de la hoja de cálculo (el «papel», con sus cabeceras, celdas y gráficos);
  - el papel de Partituras y todo lo que hay escrito en él;
  - en el navegador, la página y su barra de desplazamiento y listas desplegables (los artículos de la Wikipedia también);
  - las páginas del Procesador, del maquetador y del lector de PDF, y las fotos, el vídeo, la cámara y el juego, que ya se
    copiaban tal cual.
- **La página de inicio del navegador** («Internet») tiene ahora una versión clara. Se escribe la que toca según el tema al abrir
  una pestaña o pulsar Inicio.
- **La barra** se pinta siempre con el tema del escritorio, la pinte quien la pinte.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, tema claro: Procesador, hoja, navegador, maquetador, Partituras, PDF, Imágenes, Media, YouTube, Cámara y Captura, una tras otra | todas con barras y menús claros; la cuadrícula de la hoja y el papel de la partitura, blancos con tinta oscura (antes, invertidos: negros); la página de inicio del navegador, clara |
| La barra con esas ventanas delante y el ratón encima | clara |
| `test_partitura_gui_451` (pinta la ventana de Partituras en el anfitrión) | 77 comprobaciones, 0 fallos |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint): 14 bien, ninguna falla |

El videojuego (sin ROM) y la Wikipedia (sin archivo ZIM) no abren ventana en el emulador de pruebas. Su contenido (la imagen del
juego y la página del artículo) se copia o se pinta como en las demás.

Archivos: `src/ui/gui.c`, `src/ui/gui_horizonte.c`, `src/apps/hoja_gui.c`, `src/apps/partitura_dibujo.inc`,
`src/apps/browser.c`, `tests/layhost/fbhost.c`. Marcas: `SOMA_509_TEMA_APPS`.
