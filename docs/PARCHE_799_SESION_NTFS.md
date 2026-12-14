# Parche 799: la máquina de la sesión, con ntfs-3g

Marcador: `SOMA_799_SESION_NTFS`.

## Qué pasaba

En una máquina recién preparada con `tools/prepara_sesion.sh`, `make test` fallaba en `test_ntfsw_428`: la prueba de escribir en
NTFS necesita `mkntfs`, `ntfscat`, `ntfsls`, `ntfsfix` y `ntfsresize` (el paquete `ntfs-3g`), y sin ellos no se omite: falla. Se
vio al comprobar la tanda 795-798.

## Lo que cambia

- `tools/prepara_sesion.sh` instala `ntfs-3g` con los demás paquetes y, en su comprobación final, mira que estén `mkntfs`,
  `ntfscat`, `ntfsfix` y `ntfsresize`.

## Pruebas

- `tests/test_mac_check_757.py` (+1): el script instala y comprueba ntfs-3g.
- `sh tools/prepara_sesion.sh` en la máquina de esta sesión: todo «bien», y `test_ntfsw_428` pasa.
