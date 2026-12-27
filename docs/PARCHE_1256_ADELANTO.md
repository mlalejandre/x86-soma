# Parche 1256: los discos de SOMA PC y SOMA MAC: más rápidos, y un fallo que estropeaba datos

<!-- SOMA_1256_ADELANTO -->

Va encima del 1255. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## El fallo

Lo que se lee y se escribe en el disco pasa por el mismo búfer que la carpeta S:, el CD y los informes. Si una de esas cosas se colaba en medio, pisaba el sector:

- **Con la música de un CD sonando**, SOMA PC podía escribir en el disco duro un trozo de música en lugar de los datos. Es el caso grave: estropeaba el disco sin avisar.
- **Con las órdenes `abrir somapc texto` y los informes** (también el de SOMA MAC), el programa recibía el texto en lugar del sector que estaba leyendo.

Apareció al medir la velocidad: los datos leídos no cuadraban. Ahora, si algo va a usar el búfer con un sector a medias, ese sector se vuelve a pedir.

## La velocidad

Cada lectura es un viaje de la máquina a su ventana, y casi todo el tiempo era espera.

- **Sectores por adelantado**: cuando una lectura sigue a la anterior, se traen 64 de una vez. 2.048 sectores seguidos, de uno en uno, pasan de 2.048 viajes a 33. Las lecturas sueltas piden lo justo. Escribir encima o cambiar el disco olvida lo que hubiera.
- **Menos espera en cada viaje**: la ventana dormía un milisegundo entero; ahora mira antes si la respuesta ya está.

En QEMU, 8.000 sectores seguidos y 2.000 salteados bajan de unos 4,1 a 2,6 segundos. Ahí casi todo es emular; en un ordenador de verdad pesan más los viajes, pero no está medido.

## Cómo está hecho

- `src/apps/maq_adelanto.h`: los sectores por adelantado, para las dos máquinas.
- `repite`, en `pc_motor.c` y `mac_motor.c`: el sector que hay que volver a pedir.
- `orden` y `g_cerca`, en `pc_app.c` y `mac_app.c`: la espera corta.

## Comprobado

- `test_adelanto_1256`, en `make test`: 60.000 lecturas y escrituras con el CD y los informes colándose; un sector malo en medio de los adelantados; y cambiar el disco. Con el código anterior, falla.
- `tests/prueba_somapc_adelanto_1256.py`, dentro de SOMA en QEMU: lo leído es lo que hay en la imagen. Con la versión anterior no lo era.
- **Sin comprobar**: que esto explique algún fallo visto con Windows. Quien haya tenido música de CD sonando mientras se escribía en C: debería pasar SCANDISK.

## Archivos protegidos

No toca ninguno.
