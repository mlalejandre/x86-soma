# Parche 1249: LC 475, Centris 650, Quadra 650 y Performa 580 y 630

<!-- SOMA_1249_MAC_QUADRA -->

Va encima del 1248. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

Cinco Mac más, los del 68040, de 1993 a 1995. Con ellos **se pueden encender todos los Mac que tienen ficha**.

| | Procesador | Pantalla | ROM que le vale |
|---|---|---|---|
| LC 475 | 68LC040 a 25 MHz | 640 x 480, 832 x 624 o 1024 x 768 | LC 475 o Quadra 605 (FF7439EE) |
| Centris 650 | 68040 a 25 MHz | lo mismo | Centris 610 o 650 (F1A6F343); Quadra 610, 650 u 800 (F1ACAD13) |
| Quadra 650 | 68040 a 33 MHz | lo mismo | las mismas dos |
| Performa 580 y 630 | 68LC040 a 33 MHz | 640 x 480, 832 x 624 o 512 x 384 | Performa 580 o 630 (06684214 o 064DC91D) |

Llevan 32 MB, que es lo que pide Mac OS 8.1 para ir holgado. De 2 a 256 colores, y miles de colores hasta donde da la memoria de vídeo, que es de 1 MB. El sistema que mejor le va a cada uno está en su ficha.

## Cómo está hecho

`src/apps/mac_040.c`: la memoria, la pantalla (DAFB en los tres primeros y Valkyrie en los Performa), los dos VIA, el sonido por orejas y el número de cada placa. Cuda, el sonido y la disquetera vacía son los de la familia LC. El SCSI, el IDE y la Ethernet contestan que no hay nada enchufado: los discos los lleva el controlador de SOMA, como en los demás.

## Comprobado

- `tests/test_mac_quadra_1249.c`, en `make test`, con una ROM de prueba propia: los cinco, con todos sus monitores, y 1.200.000 accesos al azar a sus registros.
- `test_mac_app_1224` y `test_fichas_1227`: se eligen, se encienden desde su ficha y cada uno guarda sus discos y sus ajustes.
- **Sin comprobar**: con las ROM de Apple, porque aquí no las hay. El autor las tiene. Si alguno se queda parado, `abrir somamac informe`.

## Qué falta

- El Lisa.

## Archivos protegidos

No toca ninguno.
