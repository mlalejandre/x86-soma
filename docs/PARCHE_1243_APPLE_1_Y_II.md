# Parche 1243: el Apple 1 y el Apple II

<!-- SOMA_1243_APPLE_1_Y_II -->

Va encima del 1242. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Lo pidió el autor el 27-12: «Podríamos incluir también el Apple 1, el Apple 2 y lisa por completitud?». El Lisa va aparte.

## Qué cambia

SOMA MAC empieza ahora por el principio: el Apple 1 (1976) y el Apple II (1977), con su ficha, su dibujo y su sistema recomendado. Son doce ordenadores.

Las ROM van en la misma carpeta, «Mi unidad / SOMA MAC / ROM», y como siempre las pone el autor. No importa cómo se llame el archivo:

| Archivo | Tamaño | ¿Hace falta? |
|---|---|---|
| Monitor del Apple 1 | 256 bytes | sí |
| BASIC del Apple 1 | 4 KB | no; con él, se entra tecleando `E000R` |
| Apple II o II Plus | 12 KB (de D000h a FFFFh) | sí |
| Disquetera Disk II | 256 bytes | no: SOMA lleva una propia |

## Cómo se usan

- **Apple II**: disquetes de 140 KB (`.dsk`, `.do`, `.po` y `.nib`), en dos unidades. Con uno puesto, arranca de él; sin ninguno, sale el BASIC. El ratón hace de mandos, su botón y Alt son
  los dos botones, **F12 es la tecla RESET** y el monitor puede ser de color, verde o ámbar.
- **Apple 1**: no lleva discos. `abrir somamac teclea TEXTO` escribe por uno.
- Los disquetes del Apple II se recuerdan aparte de los de los Mac.

## Cómo

- `ap_maq.c`: las dos máquinas, sobre el 6502 que ya tenía SOMA (`cpu6502.c`, el de la NES), con el modo decimal puesto. Va en el mismo proceso de ring 3 que los Mac: `mac_motor.c` elige.
- **La disquetera se imita grupo a grupo**, un byte cada 32 ciclos, como la de verdad: el programa la lee contando el tiempo. Lo que se escribe vuelve a la imagen a los 0,3 segundos.
- La ROM propia de la disquetera solo lleva las cuatro marcas por las que se la reconoce. Al llegar a C65Ch, que es donde los programas piden un sector, lo da la máquina. Un sistema que
  copie esa ROM a otro sitio, como algunas versiones de ProDOS, puede necesitar la de Apple: basta con dejarla en la carpeta.
- `struct maq_ctl` lleva una cola de letras (versión 3): a estos dos se les dan letras y no teclas.
- La letra de la pantalla es de SOMA, dibujada para esto.

## Lo que falta

El Apple IIe (128 KB y 80 columnas), las imágenes `.woz` y las cintas. Aquí no hay ninguna ROM de Apple ni ningún DOS: se ha probado con ROM y disquetes propios. Arrancar el
DOS 3.3 de verdad lo prueba el autor.

## Cómo se prueba

- `test_apple_1243`: el terminal, el teclado, la tarjeta de lenguaje, los mandos, el altavoz, arrancar de las tres clases de imagen, leer con un programa que cuenta el tiempo, y escribir un
  sector como lo hace el DOS y volver a leerlo.
- `test_mac_app_1224`, `test_fichas_1227` (28 fichas) y, en QEMU, `prueba_somamac_color_1226.py`.

## Archivos protegidos

No toca ninguno.
