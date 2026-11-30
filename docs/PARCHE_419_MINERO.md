# Parche 419 — El Minero (9): con la fecha del original

Hasta ahora, lo que El Minero copiaba o recuperaba quedaba con la fecha de la copia. Ahora cada archivo queda con su **fecha de
modificación de siempre**, como al copiar en Windows, y las fotos y los documentos siguen ordenándose bien por fecha.

- NTFS y ext4 guardan la fecha en UTC: en el exFAT de destino se pone en UTC y marcada como UTC (Windows y Linux la enseñan en su
  hora).
- FAT y exFAT guardan la hora local tal cual: se pone tal cual.
- Vale para copiar (en la ventana y con `minero cp`) y para recuperar borrados. Lo encontrado por firmas no tiene fecha.

Por dentro:
- `exfat_fecha()` (exFAT) y `unid_fecha()` (unidades).
- Un campo nuevo, `fecha`, al final de `struct mn_dest`: si no se pone, no se hace nada.
- `mn_unix_dos()`, la cuenta inversa de `mn_dos_unix()`.

## Pruebas

`python3 tests/test_minero_419.py` (en `make test`, con ASan/UBSan):
- 100000 fechas de ida y vuelta.
- `exfat_fecha` en un archivo y en una carpeta, comprobada después de montar otra vez.
- Una copia con el motor de El Minero desde un NTFS, un ext4 y un FAT16 (las imágenes guardadas de 408, 409 y 417) a un exFAT:
  cada archivo copiado tiene la fecha del original.
