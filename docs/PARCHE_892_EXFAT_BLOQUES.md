# Parche 892 — exFAT lee las carpetas a bloques y las guarda en memoria

<!-- SOMA_892_EXFAT_BLOQUES -->

Segundo de la serie de la búsqueda de ROM. El 890 midió que buscar cada ROM costaba **5.705 órdenes USB**. En el ThinkPad, una
búsqueda hizo medio millón de órdenes en un minuto, una por sector. Con unas 15.000 ROM, eso eran horas.

## Qué pasaba

exFAT guardaba en memoria **un solo sector** de carpeta y uno de la FAT. Para buscar un nombre, recorría la carpeta desde el
principio, sector a sector, y cada sector era una orden USB entera. Cuando el nombre no estaba (las carátulas que se buscan al
lado de cada ROM y que casi nunca existen), se leía la carpeta **entera**. Eran cinco veces por ROM, y en una carpeta de 3.000 ROM
eso son unas 950 órdenes cada vez.

## El arreglo

- **Las carpetas y la FAT se leen a bloques de 32 KiB** alineados (64 sectores, una sola orden USB) y se guardan.
- **El espacio:** hasta **256 bloques (8 MiB) por volumen**, de 4 en 4 con el menos usado fuera (`struct exfat_bc`). La carpeta
  de ROM entera, con sus 15.000 nombres (unos 2 MiB), cabe de sobra. Si no hay memoria se prueba con menos y, si tampoco, se
  hace como antes.
- **Las escrituras** van al disco como siempre y, además, al bloque guardado si lo está. Si una escritura falla, ese bloque se
  olvida. Así, lo que se ve con los bloques es siempre lo mismo que hay en el disco.
- **Los datos de los archivos** (sectores enteros) **no pasan por aquí**: leer una ROM o un vídeo no echa a las carpetas.

Lo cambia `exfat.c` (`rd_meta`, `bc_sector` y `bc_escrito`). `sec_get` y la FAT sacan el sector del bloque. El resto de exFAT no
cambia.

`planificador usb cuentas` dice, para Mi unidad y `/modelos`, cuántos sectores de carpeta o de FAT se sirvieron de memoria y
cuántos bloques se leyeron del pendrive.

## Medido (QEMU, `tests/prueba_lectura_usb_890.py`, 3.000 ROM)

| | 890 | 891 | **892** |
|---|---|---|---|
| órdenes USB por ROM, como «Buscar ROM» | 5.705 | 5.705 | **1** |
| tiempo por ROM | 413 ms | 604 ms* | **46 ms** |
| las 3.000 ROM | unos 20 min | unos 30 min* | **unos 2 min** |
| un hilo interactivo que toca Mi unidad: media / lo que más esperó | 290 / 553 ms | 45 / 228 ms | **0,1 / 1,2 ms** |
| el cerrojo de las unidades, lo más que lo tiene la búsqueda | 161 ms | 263 ms* | **15 ms** |

\* Con otra compilación en marcha en la misma máquina.

Lo que queda por ROM (46 ms) ya es CPU: buscar 5 nombres que no están recorre la carpeta en memoria. Lo quita el siguiente
parche, porque la búsqueda mira el listado de la carpeta en vez de preguntar nombre a nombre.

## Pruebas

`test_exfat_bloques_892` (nuevo, en `make test`):

- Una carpeta de 3.000 ROM: listarla cuesta 142 órdenes de 32 KiB en vez de 1.128 de un sector. Aquí la carpeta creció
  intercalada con los datos, con clusters de 4 KiB, y cada cluster cae en un bloque.
- Buscar como «Buscar ROM» en 200 ROM (el tamaño y 5 carátulas) ya no lee **nada** del disco. La cabecera de cada ROM, una
  orden.
- **Coherencia:** 3.000 operaciones al azar (crear, reescribir, añadir, borrar y renombrar, en dos carpetas, con archivos de hasta
  200 KB). Se compara todo con una copia en memoria por el camino, al final y montando de nuevo, con los bloques y sin ellos (sin
  memoria para el cache). Si las escrituras no pasaran al bloque guardado, fallarían 404 comprobaciones.

`test_exfat_267`, `test_exfat_cadena_535` y `test_minero_*` siguen bien.
