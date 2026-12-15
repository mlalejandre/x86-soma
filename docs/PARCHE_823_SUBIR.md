# Parche 823: subir archivos desde el navegador

Marca: `SOMA_823_SUBIR`. Primera parte del cuarto punto del plan del navegador (formularios).

## Lo que cambia

Hasta ahora, un `<input type="file">` decía «La selección de archivos no está soportada». No se podía adjuntar nada en un
webmail ni subir una foto a ningún formulario. Ahora:

- Un clic en el campo abre el **selector de archivos** de SOMA, dentro de la ventana del navegador:
  - Arriba, las carpetas de la persona (Documentos, Imágenes, Descargas, Vídeos, Audio), un botón para subir un nivel y la
    carpeta en la que se está.
  - Las carpetas salen primero. De los archivos solo salen los que admite el campo (`accept`: `image/*`, `.pdf`, `image/png`...),
    con su tamaño.
  - Un clic en una carpeta entra; en un archivo, lo elige. Si el campo admite varios (`multiple`), los archivos se marcan y
    «Subir» los manda.
  - También con el teclado: flechas, Intro, Retroceso (subir) y Esc (cancelar).
  - Sin la unidad de la persona, se abre `/tmp`. Se recuerda la última carpeta usada.
- El campo dice, en español, «Elegir archivo» y el nombre de lo elegido (o «Ningún archivo seleccionado»).
- Al enviar el formulario (`multipart/form-data`), va cada archivo con su nombre, su tipo y su contenido tal cual. Sin
  multipart va solo el nombre, como en Chrome.
- El JavaScript de la página ve `input.files` (nombre, tamaño, tipo) y recibe `input` y `change`.

## Seguridad

El proceso del navegador (aislado, en ring 3) solo puede leer archivos del disco mientras la página es local. Una página de la
red puede leer ahora **solo los archivos que la persona acaba de elegir** en el selector (`web_r3_permite`). La lista se olvida
al ir a otra página. Desde el selector no se puede subir a la raíz del sistema, y los archivos ocultos y los secretos del VFS
siguen sin salir.

## Cómo

- `web_page.c`:
  - El clic en el campo lo pide a la interfaz (`pide_archivo`, `pide_seq`, `pide_acepta`, `pide_multi`).
  - `wp_set_files` apunta lo elegido; `add_archivos` lo mete en el formulario.
  - `wd_archivo` da `input.files` al JavaScript.
- Canal (`web_r3_abi.h`, `websvc.c`): la orden `W3C_SET_FILES` y la petición en el estado.
- Núcleo (`web_r3.c`): `web_r3_permite` y la comprobación en `SYS_WEB_FS`.
- `browser.c`: el selector (`pk_*`). La carpeta la lista el hilo trabajador, para que el escritorio no espere al pendrive.

## Pruebas

- `tests/test_subir_823.py` (18 comprobaciones): lo que une el motor, el canal, el núcleo y la interfaz.
- `navegador subir` en QEMU (página local): «BIEN: 3 de 3». Comprueba que el selector sale, que lista `/tmp` con el archivo y su
  tamaño, y que el JavaScript ve el nombre y el tamaño.
- `tests/prueba_subir_823.py`: de punta a punta con una página de la red. Un servidor en el anfitrión sirve el formulario. En QEMU
  se elige el archivo y se envía, y el servidor comprueba que llegan el nombre, el tipo, el contenido y el otro campo. Da «BIEN».

## Lo que no hace todavía

`FileReader` y leer el contenido desde el JavaScript (`file.text()`, vista previa de una imagen antes de subirla), y arrastrar un
archivo a la página.
