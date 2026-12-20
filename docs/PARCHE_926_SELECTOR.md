# Parche 926: un solo cuadro de abrir y guardar para todas las aplicaciones (SOMA_926_SELECTOR)

Petición: «un menú unificado para todas las aplicaciones a la hora de guardar o abrir un archivo, navegable; en muchas solo hay
una barra de dirección y no un sistema para seleccionar visualmente un destino o un origen».

## El cuadro

Sale dentro de la ventana de la aplicación, con lo de detrás oscurecido:

- **Arriba**: el título («Abrir un documento», «Guardar como», «Exportar en STL»...), el botón de **subir** y la **ruta en migas**
  («Equipo › Mi unidad › Documentos»): cada trozo se pulsa para ir allí. Al guardar, **Nueva carpeta**.
- **Izquierda, los sitios**: Mi unidad y sus carpetas de siempre (Escritorio, Documentos, Descargas, Imágenes, Música, Vídeos, las
  que haya) y cada USB enchufado. Si la ventana es estrecha, se ocultan (siguen en las migas).
- **En medio, la lista**: carpetas primero y luego los archivos, ordenados por nombre (sin mayúsculas, «foto2» antes que «foto10»),
  con su icono y su tamaño. **Solo los archivos que la aplicación sabe abrir**; con «Todos los archivos», todos. Un clic elige,
  doble clic abre la carpeta o el archivo. La rueda (y el arrastre con el dedo, del 910) desplaza.
- **Abajo**: al guardar, el **nombre** (si no lleva una extensión que valga, se le pone la de la aplicación: «carta» →
  «carta.docx»); los avisos (nombre que no vale, carpeta donde no se puede guardar...); Cancelar y Abrir / Guardar / Elegir carpeta.
- **Antes de pisar un archivo**, pregunta: «Ya existe un archivo con ese nombre. ¿Quieres reemplazarlo?».

Teclado: flechas, Re Pág / Av Pág, Inicio / Fin, Intro (abrir la carpeta o aceptar), Retroceso (subir; al guardar, borra en el
nombre), Tab (entre la lista y el nombre), Esc, y escribir para saltar al archivo que empieza así.

No se sale de lo de la persona: lo más alto («Equipo») es Mi unidad y los USB. Se guarda en Mi unidad, en `/tmp` y en los USB que
se pueden escribir (exFAT); en los FAT de solo lectura, se abre pero no se guarda (lo dice).

## Dónde

| Aplicación | Antes | Ahora |
|---|---|---|
| Bloc de notas | su propio explorador (sin sitios ni migas) | Abrir y Guardar como con el cuadro |
| Procesador de textos | barra con la ruta escrita | Abrir, Guardar como e Insertar imagen |
| Hoja de cálculo | barra con la ruta escrita | Abrir, Guardar como y Exportar (XLSX, ODS, CSV: propone ese formato) |
| Partituras | barra con la ruta escrita | Abrir, Guardar como y Exportar (MIDI, MusicXML, ABC) |
| Modelado 3D | barra con la ruta escrita | Abrir, Guardar como y Exportar OBJ / STL |
| Compresor | rutas escritas en sus cuadros | botón «Elegir…» junto a cada una (abrir, extraer en: una carpeta, guardar como) y «Añadir archivo…» / «Añadir carpeta…» |
| VPN | ruta del .conf escrita | «Elegir archivo…» (y se lee) |

Las rutas escritas siguen valiendo donde las había (Compresor, VPN).

## Cómo está hecho

- `src/ui/selector_logica.h`: lo que no dibuja ni lee el disco (subir, unir rutas sin cortarlas, migas, extensiones del filtro,
  orden, el nombre al guardar, buscar escribiendo, la fila bajo el ratón). Se prueba en el anfitrión.
- `src/ui/selector.c` / `selector.h`: el cuadro. Lee las carpetas como Archivos (`unid_listar` para Mi unidad y los USB exFAT,
  `medios_fat_listar` para los FAT), crea carpetas con `vfs_unid_mkdir` y sabe dónde se puede guardar con
  `usuario_ruta_escribible`. Una aplicación guarda un `struct selector`, lo abre con `selector_abre(modo, título, carpeta, nombre,
  extensiones)` y le pasa dibujo, clics, teclas y rueda; cuando devuelve `SEL_LISTO`, `selector_ruta()` es lo elegido. Tres modos:
  abrir, guardar y elegir carpeta.

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_selector_926` (anfitrión, ASan/UBSan): rutas, migas, filtro, orden, nombre al guardar, buscar, filas; 200 000 nombres al azar | 677 431 comprobaciones, 0 fallos |
| `tests/prueba_selector_926.py` (QEMU con un pendrive de SOMA): el cuadro del Bloc en Documentos; guardar un documento nuevo como «prueba» → `/usuario/Documentos/prueba.txt` dice «hola» | ok |
| A mano en QEMU: Procesador (abrir), Bloc (pisar `notas.txt`: pregunta) | ok |
| Las pruebas de las aplicaciones (Procesador 368-459, Partituras 451, Modelado 3D 813, Compresor 460, VPN 371): ahora comprueban que se abre el cuadro comun (modo, carpeta, nombre propuesto y extensiones) y eligen con `tests/stubs_selector.c`, un doble que hace lo mismo que el de verdad con Intro | ok |
| `make WERROR=1` x86_64 y aarch64 | sin avisos |
