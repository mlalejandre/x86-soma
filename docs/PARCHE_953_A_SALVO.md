# Parche 953: el trabajo sin guardar no se pierde

<!-- SOMA_953_A_SALVO -->

Salió de hacer tareas como un usuario: escribir una carta, guardarla, seguir escribiendo y cerrar. La ventana se cerraba sin avisar. Y con
tres documentos a medias, el menú de apagar apagaba.

## Qué cambia

- `her_inst_dirty()` mira ahora todas las aplicaciones con documentos. Es la misma pregunta para la ×, Alt+F4 y las ventanas apartadas.
- `gui_salvo.c` hace la lista de lo pendiente, con la ventana abierta o no (el Procesador de textos, por ejemplo, guarda sus documentos en
  memoria aunque se cierre su ventana), y sabe guardar cada cosa.
- **Nunca pisa otro archivo.** Lo que tiene archivo se guarda en él. Lo que no, con un nombre propio si es libre; si no, en
  `Documentos/Sin guardar` y con un número. Un documento nuevo toma el nombre de su primera línea.
- **El botón de encendido** (ACPI) y `apagar`/`reiniciar` en el Terminal llaman a `gui_salvo_copias()`: siempre copias aparte, porque
  nadie ha dicho que quiera guardar encima.
- Montaje, que se guarda solo cada 8 s, se guarda también en ese momento.
- `ls` une las palabras de una ruta con espacios, separa la carpeta del filtro y avisa si no existe.

## Pruebas

- `test_salvo_953.c` compila `gui_salvo.c` con aplicaciones de mentira: a dónde va cada cosa, que las copias no pisan nada aunque se repitan,
  el disco lleno y los nombres largos.
- En el sistema en marcha: una carta, una nota y una hoja sin guardar, «Guardar todo y apagar», arrancar y encontrarlas. Lo mismo con el
  botón de encendido.
