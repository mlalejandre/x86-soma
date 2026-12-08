# Parche 621 — Listo para publicar en GitHub (parches 539 a 620)

<!-- SOMA_621_GITHUB -->

Lo publicado en GitHub llega hasta el 538. Este parche pone al día la documentación y los exportadores con lo que ha entrado
después:

- gastar lo mínimo: el escritorio que duerme y las medidas (539-569);
- seguridad y uso diario: procesos aislados en direcciones al azar, la caja fuerte, el reproductor aislado, actualizar con vuelta
  a la anterior y la hora por la red (570-588);
- Bluetooth (589-598);
- la lista de la valoración de la 0.3 (599-612);
- carpetas compartidas, captura y grabación HD en la barra, batería, pantalla táctil, lector de huellas y emoji (613-620).

Además arregla un fallo que salió al grabar el vídeo de presentación y cambia una línea de texto. **Necesita `make`.**

## Arreglos

- **Fallo de página al arrancar en equipos con los dispositivos PCI a partir de 2 GiB** (`src/core/thread.c`). Las pilas de
  los hilos del núcleo estaban a 2 GiB (`0x80000000`, 64 MiB de ranuras). En un PC donde el firmware pone los registros de los
  dispositivos PCI justo ahí (QEMU con OVMF y 2 GiB de RAM: la Ethernet en `0x808A0000`), la página de guarda de una pila podía
  quitar el mapa de un dispositivo. Desde el 606, que reparte las ranuras al azar, pasaba en alrededor de uno de cada diez
  arranques: el hilo `netd` tocaba la Ethernet y el sistema se paraba en la etapa 13/13 (el informe culpaba, por error, a la pila
  del hilo `teclas`). Las pilas pasan a 384 GiB, dentro de `PML4[0]` como el montón, lejos de la identidad, del montón (256 GiB
  + 4 GiB) y del espacio de usuario (`PML4[1]`). Comprobado: cinco arranques seguidos desde la imagen del pendrive con OVMF y
  2 GiB, sin fallos; `test_sched` (223 comprobaciones) y `boot-smoke` bien.
- **`somafetch`** decía «SOMA v0.2 Operational» en la Terminal; ahora «SOMA 0.3 pre-beta: en marcha» (`src/agent/shell.c`).

## Documentación

- **`README.md`**: arriba, el aviso de esta publicación (539-620). El del 538 pasa a «Publicación anterior», resumido, y el del
  508 a «Antes». El del 467 sale de la cabecera; su contenido sigue en las secciones de cada aplicación y en el `CHANGELOG`. Las
  líneas de cada novedad (586-620) ya estaban en su sitio.
- **`CLAUDE.md`**: el estado hasta el 621 y lo que queda de la valoración (varios monitores y HiDPI, punto de acceso Wi‑Fi, el
  protocolo del lector de huellas).
- **`CHANGELOG.md`**: el apartado de este parche.
- **`docs/INDICE.md`**: regenerado (`python3 tools/indice_docs.py`).

## Exportadores

| Exportador | Temas nuevos |
|---|---|
| `exportar_txt.py` | `captura` (barra, H.264, MP4/MOV), `equipo` (Bluetooth, batería, táctil, huella), `sistema` (permisos, avisos, registro, cortafuegos, papelera, copias, imprimir, accesibilidad, SMB, emoji) |
| `tools/exporta_para_claude.py` | los mismos tres temas |

`src/fonts/emoji_datos.inc` (2,4 MB de imágenes) cuenta como dato generado: aparece en el índice, sin contenido. Los
exportadores siguen sin incluir claves ni `.conf` (comprobado con los temas nuevos: `smb.conf` solo aparece nombrado en el
código y en la documentación).

## La imagen del pendrive (`imagen/`)

El parche no lleva la imagen (es binaria). Después de aplicarlo, antes de subir:

    python3 construyeimagen.py --carpeta

Se ha generado aquí con el código de este parche (`--carpeta --local`): 24 MB comprimida, 5 GiB al grabarla. Arranca en QEMU con
OVMF desde la imagen como pendrive USB: menú de GRUB, escritorio, las cuatro particiones y Mi unidad con sus carpetas.

## Lo que se ha comprobado

| Paso | Resultado |
|---|---|
| `make ARCH=x86_64` y `make ARCH=aarch64` | sin avisos nuevos (el aviso RWX del enlazador de aarch64 es el de siempre) |
| `make ci` (`make test STRICT=1` y `tools/audit.py --strict`) | bien: termina sin error |
| `make ARCH=x86_64 boot-smoke` | arranca bien (5 s) |
| Cinco arranques desde la imagen del pendrive (OVMF, 2 GiB) | los cinco llegan al escritorio, sin fallo de página |
| Exportadores con los temas nuevos | bien, sin claves |
| Imagen del pendrive en QEMU + OVMF | arranca, GRUB, escritorio y `/usuario` |
