# Parche 633 — Presentaciones (2): la ventana

<!-- SOMA_633_PRES_VENTANA -->

Segundo parche de **Presentaciones**: la ventana del editor, al estilo de Keynote y PowerPoint. Se abre desde el panel (icono
naranja con una pantalla), desde Horizonte («presentaciones», «powerpoint», «diapositivas») o con `presenta` sin nada más.
Usa la misma presentación que la orden: lo que se hace en una se ve en la otra. **Necesita `make`.**

## La ventana

- **Arriba**:
  - el nombre (clic para cambiarlo);
  - **Diapositiva** abre los ocho diseños, cada uno con su vista previa;
  - **Texto** pone un cuadro y ya se puede escribir;
  - **Forma** abre las siete formas;
  - **Imagen** ofrece las imágenes de Imágenes, Descargas, Documentos y el almacén;
  - **Tema** abre los ocho temas, cada uno con su vista previa;
  - 16:9 o 4:3;
  - deshacer y rehacer;
  - **Abrir**, **Guardar** y **PDF**.
- **Izquierda**: las diapositivas en miniatura. Un clic elige una; arrastrándolas se cambia el orden. Las ocultas se ven
  tapadas. La rueda desplaza la lista.
- **Centro**: la diapositiva tal como se verá.
  - Un clic elige un elemento y le pone **ocho asas** para cambiar su tamaño. Con Mayúsculas se guarda la proporción.
  - Arrastrando se mueve, con **guías rosas que pegan** al centro y a los bordes de la diapositiva y de los demás elementos.
    Con Mayúsculas no pega.
  - Un **doble clic** en un texto (o empezar a escribir) **edita en su sitio**, con su letra, sus viñetas y el autoajuste:
    cursor que parpadea, selección con Mayúsculas y flechas o arrastrando, Inicio y Fin de línea, y arriba y abajo por las
    líneas tal como se ven.
  - **Tab** baja un nivel la viñeta y **Mayús+Tab** lo sube.
  - El doble clic en una imagen la cambia. La rueda pasa de diapositiva.
- **Debajo**: las notas del orador.
- **Derecha, el inspector**:
  - **del elemento**: tamaño de letra, negrita y cursiva, letra (la del tema, sans, serif o mono), alineación horizontal y
    vertical, viñetas o numeración, color de la letra, relleno, borde y grosor, forma, llenar o encajar la imagen, opacidad,
    sombra, animación de entrada y su paso, al frente o al fondo, y quitar;
  - **de la diapositiva**, sin nada elegido: diseño, transición y su duración, fondo, oculta, duplicar y quitar.
  - Los colores salen del tema: si se cambia el tema, todo cambia con él.

## Teclas

| Tecla | Qué hace |
|---|---|
| Escribir | Edita el texto elegido. |
| Intro | Con un elemento elegido, edita su texto; sin nada elegido, abre «Nueva diapositiva». |
| Esc | Deja de editar, quita la selección o cierra el diálogo. Sin nada de eso, cierra la ventana. |
| Tab | Pasa de un elemento al siguiente. |
| Flechas | Mueven el elemento (con Mayúsculas, más). Sin elemento elegido, cambian de diapositiva. |
| Supr | Quita el elemento o, sin elemento, la diapositiva. |
| Ctrl+Z | Deshace (hasta 40 pasos; lo escrito seguido cuenta como un paso). |
| Ctrl+Mayús+Z | Rehace. Ctrl+Y es el historial del portapapeles del sistema. |
| Ctrl+D | Duplica el elemento (o la diapositiva). |
| Ctrl+C, Ctrl+X, Ctrl+V | Copian, cortan y pegan texto o elementos enteros. |
| Ctrl+B, Ctrl+I | Negrita y cursiva. |
| Ctrl+S | Guarda. |

Los diálogos también van con el teclado: flechas e Intro.

Si ya se ha guardado o abierto, se **guarda solo** 10 s después del último cambio.

## Cómo está hecho

- `src/apps/pres_gui.c` dibuja con las mismas piezas del sistema que el resto de aplicaciones (`sysicon`, `fb`, `textfield`).
- Cada cosa que se puede pulsar se apunta al dibujarla («zonas» con su acción), así que el ratón y el teclado llaman a las
  mismas acciones.
- La edición en el sitio usa la maquetación del núcleo, que ahora se publica (`pr_maquetar_elem`, `pr_cursor_xy`,
  `pr_cursor_en`): el cursor y la selección caen exactamente donde está la letra dibujada.
- Recursos:
  - el lienzo se vuelve a dibujar solo cuando algo cambia;
  - cada miniatura se rehace solo cuando cambia su diapositiva;
  - el historial guarda el archivo en texto, no la estructura de 1,8 MB;
  - al cerrar la ventana se devuelven las miniaturas y el lienzo.

## Pruebas

`tests/prueba_pres_633.py` (QEMU, 7/7) maneja la ventana solo con el teclado. Comprueba:

- que se escribe en el sitio «uno», Intro, Tab «dos», Intro, «tres», Mayús+Tab, y el archivo guarda `uno\n\tdos\ntres`;
- que Intro, flecha e Intro crean una diapositiva de dos columnas, Ctrl+D la duplica, y Ctrl+Z y Ctrl+Mayús+Z deshacen y
  rehacen;
- que Ctrl+S guarda;
- en las capturas: el color de la aplicación, el texto en el lienzo, las viñetas rosas del tema y el diálogo de diseños.

Siguen pasando la prueba del parche 632 y las del catálogo de Horizonte (inventario, catálogo, columnas y frases).
