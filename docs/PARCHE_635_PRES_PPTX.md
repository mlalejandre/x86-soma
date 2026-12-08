# Parche 635 — Presentaciones (4): PowerPoint

<!-- SOMA_635_PRES_PPTX -->

Cuarto parche de Presentaciones: **abrir y guardar PowerPoint (.pptx)**. **Necesita `make`.**

## Uso

- En la ventana:
  - **Abrir** lista también los `.pptx` de Documentos, Proyectos, Descargas y `/presentaciones`.
  - **Exportar** ofrece **PDF** o **PowerPoint (.pptx)**, también con el teclado (flechas e Intro).
- Con la orden:
  - `presenta abre archivo.pptx` abre un PowerPoint;
  - `presenta pptx [ruta]` exporta (sin ruta, a Documentos/`<nombre>`.pptx).
- Al abrir un PowerPoint, sus imágenes se guardan al lado, en `<nombre>_imagenes/`. La presentación queda como una nueva de
  SOMA (se guarda como `.pres`): el PowerPoint original no se pisa.
- Si algo no se ha podido traer (tablas, gráficos o más de 20 elementos en una diapositiva), se avisa de cuántas cosas son.

## Escribir (`src/apps/pres_pptx.c`, en el núcleo: la presentación es de SOMA)

Sale un PPTX completo: tipos, relaciones, propiedades, presentación, patrón, diseño, **tema** (los 12 colores del tema de
SOMA y sus letras), una parte por diapositiva y, si hay, el patrón de notas y las **notas del orador**.

Cada diapositiva lleva:

- su fondo, con color o degradado;
- el **adorno del tema** como formas llamadas «SOMA-adorno», que al volver a SOMA se saltan;
- los textos, con los huecos como marcadores de PowerPoint (título, subtítulo, cuerpo): párrafos con nivel, sangría,
  alineación, viñetas del color del acento o numeración, tamaño, negrita, cursiva, color y letra (Arial, Times New Roman o
  Courier New: los mismos anchos que las de SOMA), anclaje vertical y ajuste automático;
- las formas: rectángulo, redondeado, elipse, línea (con su volteo), flecha, triángulo y estrella, con relleno,
  transparencia, borde, grosor y sombra;
- las **imágenes** dentro del archivo, cada una una sola vez. «Llenar» recorta con `srcRect` y «encajar» ajusta el marco,
  usando el tamaño de la imagen que da el decodificador aislado;
- las **transiciones** (fundido, empuja, barrido, zoom, con su velocidad);
- la marca de **oculta**.

Medidas: 1 unidad del lienzo de SOMA son 6350 EMU (una diapositiva mide 7,5″ = 1080 unidades), y el tamaño de letra en
unidades es el doble que en puntos.

## Leer (`src/apps/pres_pptx_lee.c`: en x86_64 **solo en el servicio aislado mimesvc, ring 3**; en aarch64, en el núcleo)

Un PowerPoint que llega de fuera no se analiza nunca en el núcleo. El servicio devuelve:

- el texto «SOMA-PRES 1», que el núcleo vuelve a leer y comprobar entero con `pr_lee`;
- detrás, las imágenes en bruto, cada una con su tamaño y su extensión.

Las rutas de las imágenes llegan como `pptx:N`, y el núcleo solo acepta esas: cualquier otra ruta que venga de fuera se borra.
Todo el texto pasa por un filtro de UTF-8 y de caracteres de control.

Lo que entiende:

- el tamaño de la diapositiva (16:9 o 4:3 según su forma), el orden y las ocultas;
- el **tema** (colores `schemeClr`, `sysClr` y `prstClr`);
- el **fondo**: el de la diapositiva o, si no tiene, el del diseño o el del patrón;
- los cuadros de texto y los **marcadores**. Si la diapositiva no da su sitio, lo toma del diseño o del patrón, como hace
  PowerPoint;
- los párrafos con nivel y alineación. Las viñetas o la numeración se ven; el cuerpo hereda las viñetas del patrón;
- el tamaño, la negrita, la cursiva, el color y la familia de letra de la primera tira;
- el texto de las autoformas, centrado como en PowerPoint;
- las formas (las que no tiene SOMA, como rectángulo), el relleno, el borde y su grosor, la transparencia y el estilo de la
  forma (`p:style`);
- las **imágenes**;
- los **grupos**, aplanados con su transformación;
- las conexiones (líneas);
- las transiciones (las demás, como fundido);
- las **notas**.

El nombre sale de `docProps/core.xml`. El tema de SOMA se elige según lo claro u oscuro que sea el fondo.

## Pruebas

`tests/test_pres_635.c` (anfitrión, con ASan, 1759 comprobaciones), en 16:9 y en 4:3:

- una presentación con todo se escribe y se vuelve a leer: el nombre, las diapositivas, el formato, la imagen, el título, las
  viñetas con niveles, las notas, la transición, la oculta y su fondo, la elipse con texto, la estrella al 50 %, la línea, el
  texto numerado con negrita, cursiva, derecha, abajo, serif y su tamaño, las dos columnas;
- todo en su sitio, con ±1 de redondeo;
- 2000 mutaciones al azar: el lector nunca se rompe y lo que devuelve siempre es un «SOMA-PRES» válido.

`tests/prueba_pres_635.py` (QEMU, 8/8) usa un `.pptx` hecho por python-pptx con los diseños de Office. Comprueba:

- que un `.pptx` roto da un error y el sistema sigue;
- que el bueno se abre (3 diapositivas, 1 imagen, 0 avisos);
- que la foto queda guardada igual que estaba;
- el dibujo: la foto roja y la elipse verde;
- que el PowerPoint que exporta SOMA lo abre python-pptx con sus textos, sus notas y la foto, y LibreOffice lo convierte a un
  PDF de 3 páginas igual al dibujo de SOMA.

Siguen pasando 632, 633 y 634.

## Pendiente

- Las animaciones de entrada aún no se exportan a PowerPoint (su XML de tiempos es aparte).
- Las tablas y los gráficos de un PowerPoint aún no se traen: se cuentan en los avisos.
