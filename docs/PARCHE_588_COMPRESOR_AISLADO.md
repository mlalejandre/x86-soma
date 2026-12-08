# Parche 588 — El Compresor, fuera del núcleo

<!-- SOMA_588_COMPRESOR_AISLADO -->

Quinta sugerencia de la valoración del sistema: **sacar de ring 0 lo que abre archivos ajenos**. Repasando qué quedaba, el
procesador de textos y la hoja de cálculo ya leían DOCX, ODT, XLSX y ODS en el proceso aislado `mimesvc` (parches 358 y 368) y el
visor de imágenes decodifica en `imgdec` (138). Lo que seguía en el núcleo era el **Compresor**: reconocer el formato y leer las
cabeceras de ZIP, TAR, 7z, RAR y gzip se hacía en ring 0 (la descompresión ya iba a `zdec`, trozo a trozo). Un 7z o un RAR
preparado para romper su lector podía tumbar el sistema entero.

## El cambio

- **Un proceso por operación.** Abrir (reconocer y listar) o sacar entradas de un archivo comprimido se hace en `arcsvc`, un proceso
  de ring 3 sin archivos, red ni pantalla (solo dormir y esperar un aviso del núcleo). Ejecuta `src/apps/arc_motor.c`: lo que
  antes hacía `arc.c` con el archivo abierto (reconocer, listar ZIP/TAR/7z/RAR/GZ/XZ/BZ2/ZST/LZMA, sacar), sin cambiar nada de
  cómo se lee. Descomprime y descifra allí mismo (deflate, LZMA/LZMA2, bzip2, zstd, RAR 2.9-5, PPMd, ZipCrypto, AES de WinZip,
  7zAES, AES de RAR).
- **El núcleo solo da bytes y decide dónde se escribe.** El proceso pide al núcleo los trozos del archivo (hasta 1 MiB, con una
  ventana para no pedir lo mismo dos veces) por una región compartida (`src/core/arc_abi.h`). Cuando llega a una entrada pregunta
  al núcleo, que decide con **su** copia de la lista ya comprobada: la ruta segura (`arc_ruta_segura`), la carpeta de destino, si
  ya existe, si es la caja fuerte. Lo que sale de cada entrada vuelve al núcleo, que lo escribe. Cada petición se comprueba
  (índices, tamaños, desplazamientos, códigos de error); si no tiene sentido, el proceso se para.
- **La lista** vuelve del proceso como bytes (`arcm_lista_pon`) y el núcleo la reconstruye comprobando que cada nombre está dentro y
  terminado y que los tipos son conocidos (`arcm_lista_de`).
- **Si el proceso cae** (un archivo que rompe un lector) se dice «Este archivo ha roto el lector aislado de comprimidos (el resto del
  sistema sigue bien)», el archivo a medias se borra y el sistema sigue. Cancelar en la app para el proceso.
- **Fuera del núcleo x86_64**: `arc_flujos.c`, `arc_util.c`, `arc_7z.c`, `arc_rar.c` y `arc_motor.c` ya no se enlazan, y de
  `arc_core.c` / `arc_ops.c` solo queda lo de escribir (comprimir). En aarch64 (aún sin ring 3) y en las pruebas del anfitrión,
  `arc.c` llama al motor directamente, como antes.
- Las órdenes (`comprimido`, `extraer`, `comprimir`), la app Compresor y el gestor de archivos funcionan igual.

## Comprobado

- `tests/prueba_compresor_588.py` (nueva, QEMU con un pendrive de SOMA por USB): el núcleo ya no lleva ningún lector ni
  descompresor (se mira en `soma.elf`); se listan y extraen ZIP, TAR.GZ, TAR.XZ, TAR.BZ2, GZ, 7z (también con contraseña y nombres
  cifrados), RAR 4 (LZ, PPMd, cabecera cifrada) y RAR 5 (LZ, con contraseña), y lo extraído se compara byte a byte desde fuera;
  rutas `../../` y absolutas se quedan dentro de la carpeta; un ZIP estropeado saca lo sano y dice lo dañado sin dejarlo a medias;
  `-p` prueba sin escribir. 19 de 19.
- `test_arc_460.py`, `test_arc_461.py`, `test_arc_462.py`, `test_arc_gui_460` y `fuzz_archivos_571` (10.200 iteraciones) siguen
  bien por el camino directo. x86_64 y aarch64 compilan sin avisos. Necesita `make`.
