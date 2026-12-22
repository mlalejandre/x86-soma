# Parche 951: detalles del día a día

<!-- SOMA_951_USO_DIARIO -->

Salió de recorrer el sistema como un usuario: abrir cada aplicación desde el panel, escribir, copiar, mirar fotos y cerrar.

## Qué pasaba y qué cambia

- **Alt+F4.** No había forma de cerrar una ventana con el teclado. `console.c` cuenta la pulsación y el escritorio llama a
  `hz_cierra()`, la misma ruta que la ×: con cambios sin guardar avisa y pide repetir. No hace nada con la pantalla bloqueada, con el panel
  abierto ni a medio arrastrar.
- **La galería de Imágenes** listaba solo RamFS: al abrir una foto desde Archivos, «siguiente» llevaba al logotipo de SOMA. Ahora es la
  carpeta de la imagen, por nombre (`scan_carpeta`), hasta 160. Sin nada abierto, `Mi unidad/Imágenes`; si está vacía, las de muestra.
- **Los avisos** se dibujaban con la letra de mapa de bits, contando bytes: sin tildes ni símbolos y, si el texto era largo, con un ancho
  negativo. Además la caja se quedaba hasta el siguiente latido completo. Ahora `clip_toast_firma()` va en la firma del latido.
- **Los días del calendario** se cortaban a 3 bytes, en mitad de la «é».
- **La tarjeta «Estás en SSH»** salía aunque no hubiera sesión, y lo que se escribía en ella se perdía. `hz_captura_teclado()` pregunta
  ahora a la aplicación.
- **Archivos** decía «Esta carpeta está vacía» cuando el pendrive no estaba.

## Pruebas

`test_uso_diario_951.py` ejecuta `ag_nombre_dia3` y `scan_carpeta` (con carpetas, ocultos, demasiadas imágenes y rutas largas) y
comprueba que lo demás sigue unido. En el sistema en marcha: cada punto, con teclado y ratón.
