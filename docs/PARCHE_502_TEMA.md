# Parche 502 · Tema claro (de día) y tema oscuro (de noche)

Petición del propietario: «que el usuario pueda elegir entre dos temas: el oscuro para la noche, que es el actual, o un tema claro
para el día».

## Cómo se elige

- Panel de SOMA > Aplicaciones > **«Fondo de pantalla y tema»** (o clic derecho en el escritorio vacío): arriba, **Oscuro (noche)**
  | **Claro (día)**. Se aplica al momento.
- Orden: `escritorio tema claro|oscuro` (sin nada, dice el actual).
- Se guarda en `/etc/escritorio.conf` (`TEMA claro|oscuro`). Por defecto, oscuro: el de siempre, **idéntico** (con el tema oscuro
  no se toca ningún color).

## Cómo funciona

El tema claro no repinta a mano cada pantalla: lo aplican las primitivas de dibujo (`src/drivers/fb.c`). Mientras está puesto,
cada color de un relleno, borde, línea o texto se pasa a su versión clara **invirtiendo la luminancia percibida y conservando el
tono**: los fondos oscuros pasan a gris claro azulado, el texto claro a casi negro, los acentos a su tono más profundo (el azul
de SOMA a un azul más oscuro, el amarillo a ámbar) para que contrasten sobre claro.

Lo que **no** cambia, a propósito:
- **Las imágenes** (fotos, fondos de pantalla, miniaturas, iconos de aplicación, el lienzo de Paint): se copian tal cual.
- **El contenido de las aplicaciones de contenido**: Procesador de textos, Hoja de cálculo, PDF, Maquetador, Visor de imágenes,
  Media y YouTube, Cámara, Captura, Consolas, Partituras, Navegador y los programas SOMA. Su contenido (una página blanca, una
  partitura, una web) no debe cambiar de color; su marco y su barra de título sí siguen el tema.
- **Lo que se dibuja en un búfer propio** (documentos, PDF, la página web aislada, alguna pieza de la Calculadora).
- **Los avisos flotantes** (dictado, volumen y brillo, avisos de abajo): siempre oscuros, como un HUD.
- Las sombras oscuras muy translúcidas.

Cambia todo lo demás: la barra, el panel y la conversación con SOMA, los marcos y títulos de las ventanas, los menús, las
tarjetas (cola, apariencia, deshacer) y las aplicaciones de interfaz (Ajustes, Terminal, Calculadora, Monitor, Archivos, Notas,
Programador, Correo, Calendario, Contactos, Noticias, Agentes, Red, Discos, Wikipedia, Chat, Memoria…). Cambiar de tema invalida
las copias de las ventanas (`her_bc_gen`), así que no quedan restos del tema anterior.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, `escritorio tema claro` con Calculadora, Ajustes y Terminal | barra, marcos, Ajustes, Terminal y Calculadora en claro; los acentos se leen (el amarillo de la Calculadora pasa a ámbar) |
| QEMU, panel de SOMA en claro | panel, campo, categorías y enlaces en claro |
| QEMU, tema claro + fondo «Atardecer» + tarjeta de Apariencia | el fondo (imagen) sin tocar; la tarjeta en claro con «Claro (día)» marcado |
| Tema oscuro (por defecto) | sin cambios: `tema_c` devuelve el color tal cual |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint: 14 grupos) bien, ninguna falla; x86_64 y AArch64 compilan sin avisos. La batería completa del anfitrión se pasa sobre todo junto en el 504 |

Archivos: `src/drivers/fb.c`, `src/drivers/fb.h`, `src/ui/gui.c`, `src/ui/gui_fotograma.c`, `src/ui/gui_panel.c`,
`src/ui/gui_horizonte.c`, `src/ui/gui_ventanas.c`, `src/ui/gui_fondo.c`, `src/agent/shell_apps.c`. Marcas: `SOMA_502_TEMA`.
