# Parche 549 — El lector de PDF dice cuándo cambia (y abrir archivos ya no deja copias atrasadas)

<!-- SOMA_549_PDF_QUIETO -->

Quinto parche de la fase 1. Trae dos cosas: la versión del lector de PDF y una corrección que afecta también a Dibujar (546) y al
visor de imágenes (548).

## La versión del lector de PDF

`pdfview_version()` (`src/apps/pdfview.c`) sube con cada llamada que puede cambiar el dibujo (abrir, iniciar, clic, ratón y
rueda, teclas, portapapeles, ventana nueva o cerrada, cambiar de ventana activa). Las miniaturas de las páginas se hacen al
dibujar, dos por fotograma, como en el visor de imágenes: mientras el último dibujo haya hecho alguna, la versión cambia en cada
consulta. El selector de archivos solo lee el disco al abrirlo (con un clic), así que no hace falta nada más.

## La corrección: subir la versión también al terminar

Al probar el lector con un PDF de verdad apareció un fallo: con la orden `pdf /workspace/demo.pdf`, la ventana se titulaba
«demo.pdf» pero mostraba «Ningún documento abierto» hasta pulsar una tecla. La causa:

1. `pdfview_open_file` subía la versión **al empezar**;
2. `pdf_open` cede la CPU a mitad (el análisis va al servicio aislado);
3. mientras, el escritorio dibujaba la ventana (aún sin documento) y guardaba esa copia con la versión ya subida;
4. al terminar de abrir no se volvía a subir, así que la copia «sin documento» parecía al día.

Lo mismo puede pasar en cualquier operación que ceda la CPU a mitad y se llame desde otro hilo (la consola, el agente):

| Aplicación | Operación | Cambio |
|---|---|---|
| Lector de PDF | `pdfview_open_file`, `pdfview_open_data` | la versión sube antes y después |
| Visor de imágenes (548) | `imgview_load_file` (decodifica en el servicio aislado) | la versión sube antes y después |
| Dibujar (546) | `paint_open_file` (decodifica la imagen) | la versión sube también al terminar |

En el visor y en Dibujar no llegué a ver el fallo en las pruebas del 546 y el 548, pero el mecanismo es el mismo, así que si ya
tienes aplicados esos parches conviene aplicar este. La Terminal (547) no lo necesita: `term_print` no cede la CPU.

## Medido (`make perf-check`, QEMU TCG, el lector abierto y quieto; las dos columnas en la misma sesión)

| | 544 | 549 |
|---|---|---|
| Tiempo en reposo (HLT) | 67 % | **90 %** |
| CPU del anfitrión | 37 % | **13 %** |

## Lo que se ve no cambia

- Secuencia con un PDF real generado dentro de SOMA (`documento exportar /workspace/demo_web.html pdf /workspace/demo.pdf` y
  `pdf /workspace/demo.pdf`): abierto, zoom (`+` dos veces), bajar (`j`, `j`, espacio), ajustar al ancho (`w`), abrir y cerrar el
  selector (`o`, Esc), quieto. 544 frente a 549: el contenido es idéntico en los siete pasos. Solo cambian dos cosas que dependen
  del tiempo: la cifra de la barra de estado que dice cuánto tardó en dibujarse la página («564 ms» frente a «914 ms») y, en el
  primer paso, la fase del destello del borde que SOMA anima mientras un programa trabaja (parche 452).
- La secuencia del visor de imágenes del 548, repetida con la corrección: idéntica en los ocho pasos.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/pdfview.c`, `src/apps/pdfview.h` | `pv_ver`, `pv_pend`, `pdfview_version()`; abrir, envuelto con la versión antes y después |
| `src/apps/imgview.c` | `imgview_load_file`, envuelto igual |
| `src/apps/paint.c` | `paint_open_file` sube la versión también al terminar |
| `src/ui/gui_fotograma.c` | el lector de PDF, con versión |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- `make perf-check`, las dos secuencias de arriba y `make soak-check`.
- Aplicar sobre una copia limpia del 548, `--comprobar` y `--revertir` deja los archivos idénticos.
