# Parche 761: la carpeta de ROM se edita desde Archivos

Marca: `SOMA_761_ROMS_EDITABLES`.

## Lo que pasaba

Desde el 740 Archivos enseña la carpeta de ROM de las Consolas (`/modelos/roms`, en la partición MODELOS del pendrive) y deja
crear carpetas y archivos en ella, y la unidad MODELOS acepta escrituras ahí desde el 732. Pero renombrar, borrar, mover,
cortar y pegar preguntaban a `usuario_ruta_escribible()` (`agent_policy.h`, protegido), que solo conoce `/usuario`, `/tmp` y
`/usb`: en la carpeta de ROM no hacían nada o decían «Solo puedes guardar en Mi unidad». El diálogo de guardar y el de abrir
del Bloc tampoco la admitían.

## Lo que cambia

- `fm.c`: `fm_escribible(p)` = `usuario_ruta_escribible(p)` o la carpeta de ROM sin `..` (`fm_ed_es_roms` y `fm_ed_ruta_ok`).
  Todas las comprobaciones de escritura de Archivos usan esa función: renombrar, mover, borrar, copiar, pegar archivos,
  imágenes y texto del portapapeles.
- Cortar y pegar entre Mi unidad y la carpeta de ROM: son dos unidades distintas y no se puede renombrar de una a otra; si
  mover falla, se copia y se borra el original (antes decía «No se pudo mover el archivo»).
- `acceso_ruta_ok()` admite `/modelos/roms`: el diálogo de abrir del Bloc la lista y Archivos puede abrirse en ella.
- `savedlg.c`: «Guardar como» acepta la carpeta de ROM.
- Borrar en la carpeta de ROM es para siempre (con su confirmación): la Papelera vive en Mi unidad, que es otra partición, y
  mandar allí una ROM sería copiarla entera.

Fuera de `/modelos/roms` nada cambia: los modelos de IA (`/modelos/*.gguf`) siguen sin poder tocarse desde Archivos.

## Pruebas

- `tests/test_roms_editables_761.py` (en `make test`): Archivos solo usa `usuario_ruta_escribible` dentro de `fm_escribible`,
  borrar, mover y pegar lo usan, cortar y pegar entre unidades copia y borra, y el diálogo de guardar acepta la carpeta.
- `tests/test_acceso_363.c`: `acceso_ruta_ok` admite `/modelos/roms/...` y no `/modelos`, `/modelos/romsx` ni `..`.

## Lo siguiente

762 el motor de operaciones de archivos (copiar y mover carpetas en segundo plano), 763 la selección múltiple y 764 arrastrar y
soltar (plan en `CLAUDE.md`, «Lo siguiente»).
