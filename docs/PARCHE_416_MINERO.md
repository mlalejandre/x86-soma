# Parche 416 — El Minero (6): imágenes de disco

Una copia exacta, sector a sector, de una partición o de un disco entero, a un archivo `.img` en el pendrive de SOMA o en un USB.
Sirve para guardar un disco tal cual antes de tocarlo, para llevárselo a otro equipo o para rescatar uno que empieza a fallar.

## Cómo se usa

- En la ventana: se abre un disco a la izquierda y se pulsa **Crear imagen** (o Ctrl+I). Se elige dónde guardarla y si es solo
  esa partición o **el disco entero**. Abajo se ve la fase, el progreso, la velocidad y los sectores malos, con **Parar**.
- Con la orden: `minero imagen sda2 /usb/RESCATE` (una partición) o `minero imagen sda /usb/RESCATE` (el disco entero);
  `minero estado` y `minero cancelar`.

Junto a la imagen quedan:

| Archivo | Qué es |
|---|---|
| `sda2.img` | la imagen |
| `sda2.img.mapa` | por dónde va y qué sectores fallaron (texto); con él se sigue si se corta |
| `sda2.img.sha256` | su SHA-256, en el formato de `sha256sum -c` |
| `sda2.img.txt` | el informe: origen, fecha, resultado, SHA-256, sectores ilegibles y cómo devolverla a un disco |

## Cómo trabaja (como ddrescue)

1. **Copia**: de 1 MiB en 1 MiB. Si un trozo falla, se prueba de 64 KiB en 64 KiB; lo que sigue fallando queda a ceros y se
   apunta como pendiente, y se sigue adelante. En un disco que falla primero se salva todo lo que se lee bien.
2. **Rescate**: los pendientes se leen sector a sector (dos intentos). Lo que sale se escribe en su sitio dentro de la imagen
   (`exfat_pwrite`, nuevo); lo que no, queda ilegible y a ceros.
3. **Comprobación**: la imagen se lee entera del destino y se calcula su SHA-256. Si no hubo sectores malos, tiene que ser igual
   al SHA-256 de lo que se leyó del disco en la fase 1. Si no lo es, el destino falla y se dice bien claro.

**Se puede cortar en cualquier momento**: se cancela, se quita el USB o se apaga el equipo. Al pedir otra vez la imagen del
mismo origen en la misma carpeta, se sigue donde iba, también en la fase 2 y en la 3. El mapa guarda hasta el estado del SHA-256.
El origen se reconoce por su tamaño y por el principio y el final, no por su nombre (`sda` puede ser `sdb` otro día). Si la
imagen de esa carpeta es de otro disco, o ya está terminada, se hace una nueva (`sda2 (2).img`).

Sobre el origen solo se lee. El disco del sistema y el pendrive de SOMA no se dejan. Mientras se hace una imagen no se puede
copiar, y al revés.

## Devolver una imagen a un disco

La de un disco entero, en SOMA con **Discos > Grabar imagen** (parche 331), que escribe desde el principio del disco. Una
partición sola, por ahora, desde Linux: `dd if=sda2.img of=/dev/sdX2 bs=1M`, con cuidado. Para comprobar la
imagen en otro equipo: `sha256sum -c sda2.img.sha256`.

## Pruebas

- `python3 tests/test_minero_416.py` (en `make test`): `src/core/minero_img.c` con ASan/UBSan. Imagen limpia, con sectores malos
  e intermitentes, cortada y seguida en cada fase (40 discos), imagen que va por delante o por detrás del mapa, mapa de otro
  disco, sin sitio, destino que falla, 3000 mapas estropeados y `exfat_pwrite` en archivos seguidos y troceados. De archivo a
  archivo, igual que `dd` y con el SHA-256 de `sha256sum`.
- `python3 tests/prueba_minero_416.py` (a mano, con QEMU). En SOMA hace la imagen de una partición NTFS, la de un NVMe
  cancelada y seguida y la del disco SATA entero. También comprueba que una imagen terminada no se pisa, que no se puede copiar
  mientras tanto y que el disco del sistema no se deja. Desde el anfitrión comprueba que cada imagen es igual a su origen byte a
  byte y que su `.sha256` es el bueno.

## Lo que falta

- Imágenes que solo guarden lo usado y comprimidas (como Clonezilla). Ahora es una copia entera.
- Restaurar desde la propia ventana de El Minero (ahora se hace con Discos).
