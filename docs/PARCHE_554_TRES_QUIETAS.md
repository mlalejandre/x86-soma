# Parche 554 — Wikipedia, Discos y Noticias, en el latido tranquilo

<!-- SOMA_554_TRES_QUIETAS -->

Décimo parche de la fase 1. Estas tres aplicaciones ya tenían versión (la usan sus «tics» para saber si repintar), pero no estaban
en la lista de aplicaciones cuya ventana se guarda en copia. Con una de ellas abierta y quieta, el escritorio la volvía a pintar
entera en cada latido y la CPU estaba activa más de un tercio del tiempo.

No se habían añadido porque sus versiones no recogían lo que pintan según el reloj. Ahora sí:

- **Wikipedia** (`wiki_gui_version`): mientras algo se mueve (la rueda de carga, la barra que va y viene al descargar o
  convertir, una pregunta a la IA en marcha, las sugerencias buscándose) cambia en cada consulta, con la misma condición que su
  tic. Recoge también que la respuesta de la IA esté lista.
- **Noticias** (`noticias_gui_version`): los «hace 5 min» y la fecha de la cabecera dependen solo del minuto (`noticias_ahora`),
  y ese minuto va en la versión. Los puntos de «Buscando noticias» y de «La IA está escribiendo» cambian cada 400 ms, con la
  misma cuenta que al pintarlos.
- **Discos**: no pinta nada según el reloj.

Las tres suben además la versión al iniciarse. `src/ui/gui_fotograma.c` las añade a la lista de copia.

## Medido (`tools/perfil_reposo.py`, QEMU TCG, la aplicación abierta y quieta)

| | 553 | 554 |
|---|---|---|
| Wikipedia (sin descargar) | 36,0 % activa | **15,0 %** |
| Discos | 36,8 % | **15,3 %** |
| Noticias (sin red: sigue intentando cargar) | 34,6 % | **21,3 %** |

El ahorro de CPU se paga en memoria: la copia guardada de la ventana ocupa lo que su superficie (ancho × alto × 4 bytes) mientras
está abierta, como ya pasaba con PDF, Monitor, Imágenes o Notas. Al cerrarla se libera.

| Montículo con la ventana abierta (`ram -v`) | 553 | 554 |
|---|---|---|
| Wikipedia | 1 KiB | 4.446 KiB |
| Discos | 18 KiB | 3.198 KiB |
| Noticias | 1.110 KiB | 3.736 KiB |

Si no hay memoria para la copia, no se guarda y la ventana se pinta en cada latido, como antes.

## Lo que se ve no cambia

| Prueba | Resultado |
|---|---|
| `tools/pixeles_iguales.py`, las 33 aplicaciones contra el 544 | Wikipedia, Discos y Noticias idénticas. Distintas: el Monitor (enseña la CPU usada) y el pie del Navegador (lo que tardó en cargar la página), que no se tocan aquí |
| Wikipedia: abierta, escribir `hola` (salen las sugerencias), borrar, ratón, Esc, quieta | idénticas en los seis pasos |
| Noticias: abierta, ratón, Tab y flecha, 4 s de espera, quieta | idénticas |
| Discos: abierta, Tab, flechas, ratón, quieta | idénticas |

Sin red, Noticias se queda en «Cargando titulares…» en las dos versiones, así que los «hace N min» no se pueden ver en la prueba.
Van cubiertos porque solo dependen del minuto, que está en la versión.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/apps/wiki_gui.c` | la versión recoge las animaciones y la respuesta lista; sube al iniciar |
| `src/apps/noticias_gui.c` | la versión recoge el minuto y los puntos animados; sube al iniciar |
| `src/apps/discos_gui.c` | sube al iniciar |
| `src/ui/gui_fotograma.c` | las tres, en la lista de copia |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `make WERROR=1` (x86_64) y `make ARCH=aarch64 WERROR=1` sin avisos.
- Las pruebas de la tabla y `make soak-check`.
- Aplicar sobre una copia limpia del 553, `--comprobar` y `--revertir` deja los archivos idénticos.
