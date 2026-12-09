# Parche 661 — Doble clic en la salida: abre archivos, carpetas y enlaces

<!-- SOMA_661_CLIC -->

Lo que sale en la Terminal ya no es solo texto: un **doble clic** sobre

- una **carpeta** (`Documentos/` en un `ls`) entra en ella y la lista, como si se hubiera escrito `cd ~/Documentos` y `ls`
  (se ve escrito en la Terminal);
- un **archivo** lo abre con su aplicación: imágenes en el Visor, PDF en el Lector, hojas (`.xlsx`, `.ods`, `.csv`) en la Hoja,
  documentos (`.docx`, `.odt`, `.md`) en el Procesador de textos, comprimidos en el Compresor, audio y vídeo en el Reproductor,
  código en SOMA Studio y el resto en el Bloc de notas;
- un **enlace** (`https://...`, `www....`) lo abre en el Navegador.

Si la palabra no es nada de eso, el doble clic selecciona la palabra, como antes. El nombre se busca en la carpeta actual y, si
no está, en Mi unidad. `help` lo cuenta en su primera página.

`term_set_abrir_fn` (`term_ui.c`) avisa del doble clic; `term_abre_palabra` y `term_orden_visible` (`gui_ventanas.c`) deciden
y abren.
