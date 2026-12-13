# Parche 768: Abrir con, favoritos, archivos ocultos y expulsar un USB

Marca: `SOMA_768_ARCHIVOS_AUDITORIA`. Lo que quedaba de la auditoría de Archivos (con renombrar en lote, 769, y pestañas, 770).

## Lo que cambia

- **Abrir con...** En el menú de cualquier archivo. Sale la lista de aplicaciones: primero las que le van («La mejor», «Le va
  bien») y, siempre, el Bloc de notas y el editor de código «como texto». Con el ratón (doble clic abre) o las flechas e Intro.
  Aplicaciones: Bloc de notas, editor de código, visor de imágenes, SOMA Paint, lector de PDF, reproductor, navegador,
  Procesador de textos, Hoja de cálculo, Compresor y Partituras.
- **Favoritos.** «Añadir a favoritos» en el menú de una carpeta (o en el hueco, para la carpeta que se ve). Salen en la barra
  lateral, en FAVORITOS; al pasar el ratón, una cruz los quita. Como mucho 12; se guardan en `/usuario/.archivos/favoritos.txt`.
- **Archivos ocultos.** Los que empiezan por punto o tienen el atributo oculto (exFAT y FAT) ya no se ven; **Ctrl+H** o el menú
  («Mostrar archivos ocultos») los enseñan. También en los resultados de buscar (767).
- **Expulsar un USB.** Un botón junto a su nombre en la barra lateral, o «Expulsar este USB» en el menú dentro de él. Se desmontan
  todas sus particiones, se vacía la caché del disco y se avisa «KINGSTON: ya se puede quitar»; las ventanas que estaban dentro
  vuelven a Mi unidad. No se vuelve a montar hasta que se quita y se enchufa otra vez. Con una copia en marcha, no deja.
- La barra lateral se desplaza con la rueda (con favoritos y varios USB no siempre cabía todo).
- El menú del hueco ya no enseña las letras de antes del 763 (O, R, V).

## Cómo está hecho

- `src/apps/fm_extra.inc` (incluido en `fm.c`): las cuatro cosas.
- `src/core/medios.c`: `medios_expulsa()`; los discos expulsados se recuerdan por su nombre y su tamaño y `monta_todo` los salta
  mientras sigan enchufados; un expulsado no sale en `medios_info`. En aarch64 no hay USB externos (devuelve -1).

## Pruebas

- `tests/test_archivos_768.py` (en `make test`).
- `tests/prueba_archivos_768.py` (a mano, QEMU con el pendrive de SOMA y otro USB exFAT): el oculto no sale y Ctrl+H, favoritos
  con el menú (mira el archivo en el pendrive), «Abrir con...» y expulsar el USB con el menú.
