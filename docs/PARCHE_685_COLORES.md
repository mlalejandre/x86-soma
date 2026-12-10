# Parche 685 — `ls` y `listar` con colores

<!-- SOMA_685_COLORES -->

El listado salía todo en blanco. Ahora, como en Linux:

- **carpetas** en azul;
- **comprimidos** (zip, tar, gz, 7z...) en rojo;
- **imágenes, sonido y vídeo** en magenta;
- **programas** (.soma, .sh, .py, .js, .c...) en verde;
- el **tamaño** y la línea «Total:» atenuados, para que el nombre destaque.

Solo en lo que se ve: con una tubería o una redirección (`ls | sort`, `ls > lista.txt`) la salida sigue siendo texto sin colores.
`tc_colorea_ls` (`terminal_core.c`) reconoce las líneas del listado («  nombre   carpeta» / «  nombre   101 B») y deja tal cual
cualquier otra cosa. Pruebas: `tests/test_terminal_685.c`.
