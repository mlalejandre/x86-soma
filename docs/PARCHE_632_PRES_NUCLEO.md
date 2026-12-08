# Parche 632 — Presentaciones (1): el núcleo

<!-- SOMA_632_PRES_NUCLEO -->

Primer parche de **Presentaciones**, el equivalente de PowerPoint de SOMA. Trae el modelo, los temas, los diseños, el archivo,
el dibujo de las diapositivas, la exportación a PNG y a PDF, y la orden `presenta`. La ventana del editor llega en el siguiente
parche. **Necesita `make`.**

## Qué hay

- **Diapositivas** con hasta 20 elementos de tres tipos:
  - **texto**: párrafos, viñetas o numeración con niveles, negrita, cursiva, letra (la del tema, sans, serif o mono),
    alineación horizontal y vertical, y **autoajuste** (si no cabe, la letra baja hasta la mitad, como en PowerPoint);
  - **imagen**: llenar recortando, o encajar entera;
  - **forma**: rectángulo, redondeado, elipse, línea, flecha, triángulo o estrella, con texto dentro.

  Cada elemento tiene relleno, borde, grosor, opacidad, sombra y animación de entrada (aparece, fundido, sube o zoom, con su
  orden). Cada diapositiva tiene transición (corte, fundido, empuja, barrido o zoom, con su duración), fondo propio, notas del
  orador y la marca de oculta. Caben 100 diapositivas.
- **8 temas**: SOMA, Claro, Océano, Bosque, Atardecer, Minimal, Corporativo y Pizarra. Cada uno tiene ocho colores, letra para
  títulos y texto, y un adorno: barra, franja, círculos, raya bajo el título o marco. Los colores pueden ser «del tema» (`tN`),
  así que **cambiar de tema cambia toda la presentación**.
- **8 diseños**: portada, título y texto, dos columnas, sección, imagen y texto, solo título, cita y en blanco. Tienen huecos
  (título, subtítulo, cuerpo, cuerpo 2 e imagen) que en el editor muestran una pista («Haz clic para añadir un título») y al
  presentar no se ven si están vacíos. **Cambiar de diseño no pierde nada**:
  - los textos pasan a los huecos del mismo papel;
  - la segunda columna se junta al cuerpo;
  - lo que no tiene sitio queda como elemento libre.
- **Formato** 16:9 o 4:3. Al cambiarlo, todo se reescala.

## Cómo está hecho

| Archivo | Qué |
|---|---|
| `src/apps/pres_core.c/.h` | Puro, sin memoria dinámica, sin estado global y sin libc (se prueba en el anfitrión). Contiene el modelo, las operaciones, el archivo, la maquetación del texto, un rasterizador de formas con antialias y el dibujo de una diapositiva a cualquier tamaño. |
| `src/apps/pres.c/.h` | Los archivos, las letras de SOMA (`wf_*`), las imágenes y la orden. |

Detalles del dibujo:

- El rasterizador parte cada fila en 4 sublíneas, con x en 1/16 de píxel. Un polígono cualquiera se rellena con la regla
  par-impar, así que la estrella y la flecha salen de una pieza, sin costuras.
- El dibujo trabaja en la pila, así que se puede dibujar desde varios hilos a la vez.
- El lienzo mide 1080 de alto. Las coordenadas se guardan en esas unidades y se escalan al dibujar.
- Las **imágenes se decodifican en ring 3** (`imgdec`, con `wi_decode_fit`), a 1920×1080 como mucho. Se guardan en una caché de
  12 que olvida la que lleva más tiempo sin usarse.
- La presentación ocupa 1,8 MB y solo se reserva la primera vez que se usa.

## El archivo `.pres` («SOMA-PRES 1»)

Es texto por líneas:

- `nombre` y `tema`;
- `formato`;
- `diapo <diseño> <transición> <ms> <fondo> <oculta>`;
- `notas`;
- `elem <tipo> <papel> <x> <y> <ancho> <alto> <forma> …`;
- `texto` y `ruta`, con `\n`, `\t` y `\\` escapados.

La lectura comprueba cada número, cada nombre y que el texto sea UTF-8 válido. Si algo no cuadra, no se abre.

## La orden `presenta`

```
presenta nueva Mi charla
presenta tema oceano                      (o el número 0-7)
presenta titulo 1 El futuro de SOMA
presenta subtitulo 1 Un sistema hecho a mano
presenta diapo anade titulo-texto
presenta texto 2 Primera idea // + un detalle // Segunda idea      (// párrafo, + un nivel)
presenta elem 2 anade forma estrella
presenta elem 2 3 pos 760 340 400 400
presenta elem 2 3 relleno fbbf24          (rrggbb, tN del tema o -)
presenta elem 2 3 anim sube 1
presenta diapo trans 2 empuja 600
presenta notas 2 Hablar despacio
presenta guarda | abre <ruta> | pdf [ruta] | png <n> <ruta> [ancho] | lista
```

- Sin ruta, se guarda en Mi unidad/Documentos (o en `/presentaciones` del almacén).
- El **PDF** tiene una página por diapositiva visible, del tamaño de página de PowerPoint: 13,33″ × 7,5″, o 10″ × 7,5″ en 4:3.
- La orden la pueden usar los agentes.

## Pruebas

`tests/test_pres_632.c` (anfitrión, con ASan, 5744 comprobaciones) cubre:

- disenos y huecos, y las operaciones;
- cambiar de diseño sin perder texto y el formato 4:3;
- el archivo: ida y vuelta idéntica, 14 archivos malos rechazados y 3000 mutaciones al azar;
- la maquetación, con 3000 casos al azar en los que ninguna línea se pasa del ancho ni se pierde nada;
- el autoajuste;
- el dibujo: el fondo y el adorno del tema, las formas con antialias, las animaciones, la imagen al llenar y al encajar, y 400
  presentaciones raras dibujadas a tamaños raros.

`tests/prueba_pres_632.py` (QEMU, 14/14) crea seis diapositivas solo con la orden. Comprueba:

- que se exportan a PNG y a PDF;
- los colores del tema, las viñetas y la raya de acento;
- las dos columnas;
- la foto, decodificada en ring 3;
- la estrella y la flecha;
- la cita;
- el PDF: 6 páginas de 960 × 540 pt;
- que guardar, abrir y volver a guardar da un archivo idéntico, con las notas y las transiciones.
