# Parche 733 — Las descargas del navegador y el Gestor de descargas

Marcador: `SOMA_733_GESTOR_DESCARGAS`

## El fallo

Un enlace a un archivo (un `.zip`, una ROM, un `.iso`, un vídeo) se abría como si fuera una página. El navegador solo sabe
enseñar HTML, texto, imágenes, PDF y LaTeX, así que pintaba «Contenido no soportado», o «No se pudo cargar la página» si el
archivo pasaba de 3 MB. No había forma de bajar un archivo desde el navegador.

## El arreglo

**`src/apps/web_tipo.h`** decide qué hace el motor con cada respuesta. Ahora reconoce un cuarto caso, `WT_DESC`: lo que no se
enseña, se descarga. Cuenta como descarga:

- **Por el tipo de contenido:**
  - `application/octet-stream`, `zip`, `gzip`, `java-archive` y `epub`;
  - `application/vnd.*` (los documentos de ofimática);
  - `application/x-*`, salvo JavaScript, formularios y JSON;
  - `audio/*`, `video/*` y `font/*`.
- **Por la extensión** (solo con http y https):
  - comprimidos: `.zip`, `.7z`, `.rar`, `.tar`, `.gz`…;
  - imágenes de disco: `.iso`, `.img`, `.dmg`;
  - programas: `.exe`, `.apk`, `.deb`…;
  - ROM: `.gb`, `.md`, `.nes`, `.sfc`…;
  - audio y vídeo, fuentes y documentos de ofimática.

Excepciones:

- Una página mal etiquetada sigue siendo una página.
- Un `README.md` servido como texto se lee, no se descarga.
- Un `.pdf` servido como `octet-stream` va al visor de PDF.

El motor del navegador (protegido) no cambia: ya creaba una página «marcador» para el visor de PDF y LaTeX, y ahora la crea
también para las descargas.

El navegador (**`web_visor.c`**) ve ese marcador:

- manda la dirección al Gestor de descargas (una sola vez);
- en lugar de un error, enseña una tarjeta con el nombre del archivo, la barra de avance y la velocidad;
- en la tarjeta hay tres botones: «Abrir el Gestor de descargas», «Pausar» (o «Reanudar», o «Reintentar») y, al acabar, «Abrir la
  carpeta»;
- la barra de estado dice «Descarga».

La descarga sigue aunque se cierre la pestaña.

## El Gestor de descargas

Es una aplicación nueva, **Descargas**: icono de una flecha que baja a una bandeja, en Inicio (Internet y Mis cosas).

Cada descarga muestra:

- un icono con el color de su tipo;
- el nombre (el que dice el servidor en `Content-Disposition`, si lo dice);
- lo que lleva y lo que mide, la velocidad y el tiempo que queda;
- su barra de avance;
- los botones según su estado:

| Estado | Botones |
|---|---|
| Bajando o en espera | Pausar, Cancelar |
| En pausa | Reanudar, Cancelar |
| Error | Reintentar (sigue donde iba), Quitar |
| Completada | Abrir la carpeta, Quitar |

Arriba hay cuatro botones: «Pausar todas», «Reanudar todas», «Abrir la carpeta» y «Limpiar terminadas». También hay un campo para
pegar una dirección y «Descargar».

### Pausar de verdad, también con descargas directas

Cada archivo se baja **a trozos de 2 MB** con `Range: bytes=a-b`. Así se puede pausar en cualquier momento, aunque sea una
descarga directa sin página detrás.

**Al pausar:**

- se corta la petición en curso (netsvc la cancela);
- lo ya guardado se queda en `nombre.ext.part`, en `/usuario/Descargas`;
- lo que más se puede perder es el trozo que estaba llegando.

**Al reanudar**, se pide desde el primer byte que falta. Esto vale aunque se haya apagado el equipo en medio:

- la lista se guarda en `/etc/descargas.txt` con cada cambio;
- al arrancar, lo que manda es el tamaño real del `.part`;
- las descargas que estaban bajando siguen solas en cuanto se abre el Gestor o se baja algo nuevo.

**Si el servidor no sabe de trozos** (contesta 200 en vez de 206):

- el archivo se baja de una vez, hasta 128 MB;
- si se corta, empieza de nuevo, y la lista lo dice.

**Si hay errores:**

- un error de red se reintenta solo 4 veces, esperando cada vez más (2, 4 y 8 segundos);
- un 5xx o un 429 también se reintenta;
- un 404 o un 403 se queda en error.

**Al acabar**, el `.part` pasa a su nombre sin pisar nada: si ya existe, se guarda como `nombre (2).ext`.

### Ring 3 y prioridad

La red va por **netsvc**, en ring 3:

- con `wn_fetch_isolated_vivo`, que da las cabeceras y el avance mientras llega;
- con `direct`, para que `Range` llegue también por https.

El núcleo solo escribe los bytes en el archivo. Hay tres trabajadores con prioridad de fondo (`dl_t…`). Cada uno coge una descarga
distinta, empezando por la más antigua.

### Desde la Terminal

`descargar <url> [archivo]` sigue funcionando como siempre. Además:

| Orden | Qué hace |
|---|---|
| `descargar gestor <url>` | La añade al Gestor. |
| `descargar lista` | Enseña la lista. |
| `descargar pausa <n\|todas>` | Pausa una o todas. |
| `descargar sigue <n\|todas>` | Reanuda una o todas. |
| `descargar cancela <n>` | Cancela una. |
| `descargar quita <n>` | La quita de la lista. |
| `descargar limpia` | Quita las terminadas. |
| `descargar ventana` | Abre el Gestor. |

## Archivos

- **Nuevos:**
  - `src/apps/gestor_desc.[ch]`: el motor, lógica pura con sus ops; se prueba en el anfitrión.
  - `src/apps/gestor_app.[ch]`: las ops de verdad (netsvc, exFAT, BIGFS, o memoria si no hay disco), los trabajadores, la
    ventana y la orden.
- **Cambiados:**
  - `src/apps/web_tipo.h`: `WT_DESC`.
  - `src/apps/web_visor.c` y `.h`: la tarjeta de la descarga y `wv_estado`.
  - `src/apps/browser.c`: la barra de estado.
  - `src/agent/shell_apps.c`: las órdenes de `descargar`.
  - La aplicación nueva en `src/ui/`: `gui.c`, `gui.h`, `gui_abrir.c`, `gui_fotograma.c`, `gui_ventanas.c`, `gui_iconos.c` y
    `horizonte_catalogo.h`, más el icono en `src/icons/icons.h`.

## Pruebas

- **`tests/test_gestor_733.c`** (38 comprobaciones), con un servidor y unos archivos de mentira:
  - a trozos;
  - pausar, «apagar» (se olvida la memoria y se lee el estado guardado) y seguir: el archivo de 10 MB sale idéntico;
  - un servidor sin trozos, también cortado;
  - 404, la red caída con reintentos y espera, y Reintentar;
  - cancelar borra el `.part`;
  - nombres por `Content-Disposition` (también `filename*=UTF-8''…`), sin pisar ni salir de la carpeta.
- **`tests/test_gestor_app_733.c`** (25 comprobaciones): la ventana pintada con la fuente de verdad, con descargas en cada
  estado, los botones, pegar una dirección y las órdenes. Capturas: `733_gestor_vacio`, `733_gestor_lista`,
  `733_gestor_bajando`.
- **`tests/test_visor_289.c`**: 9 comprobaciones nuevas de `web_tipo.h`.
- **`tests/test_visor_maquina_289.c`**: 7 nuevas sobre la tarjeta de la descarga.
- **`make descargas-check`** (`tests/prueba_descargas_733.py`, 10 comprobaciones), en QEMU con SOMA de verdad y un servidor HTTP
  del anfitrión que sabe de `Range` y va lento a propósito:
  1. empieza a trozos;
  2. se pausa a medias y no avanza;
  3. se reanuda desde donde iba (`bytes=2097152-…`);
  4. acaba con el archivo idéntico (CRC32).

  Después, `navegador http://…/tobu.gb` pasa al Gestor y el `.gb` sale idéntico. Captura: `descargas_733.png`, la tarjeta en el
  navegador.
