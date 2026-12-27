# Parche 1233: los discos de las máquinas, a prueba de discos estropeados, y S: sin esperas

<!-- SOMA_1233_MAQ_DISCOS -->

Va encima del 1232. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Quinto de la serie de estabilidad.

## Buscar vulnerabilidades en los discos

El procesador de SOMA PC y de SOMA MAC corre en un proceso aislado, pero SOMA abre sus discos en el núcleo: `C:` como carpeta en Archivos, la carpeta compartida del Mac y las imágenes de CD. Esos discos pueden venir de cualquier sitio, o haberlos escrito un programa de dentro de la máquina. No tenían un fuzzer propio (el de HFS era pequeño y el de FAT no estropeaba el disco).

`fuzz_maquinas_1233` parte de discos buenos, estropea unos bytes y hace con ellos todo lo que hace SOMA, también escribir. **360.000 discos (120.000 FAT12, 120.000 FAT16 y 120.000 HFS) y 480.000 CD: ni un acceso fuera de sitio, ni un bucle sin fin.** Queda en `make test` con una pasada corta; una larga: `make test FUZZ_MAQUINAS=30000`.

También se ha revisado a mano lo que el proceso aislado le pide al núcleo (sectores, archivos, sonido, pantalla): cada valor se lee una sola vez o se copia antes de mirarlo. La comprobación del número de sectores multiplicaba antes de comparar y podía dar la vuelta a 32 bits; no se podía aprovechar, pero ahora se compara bien.

## La unidad S: de DOS

- **Cada lectura leía la carpeta entera.** Para encontrar `DATOS.BIN`, SOMA listaba su carpeta y las de encima en cada petición, y un juego que lee de 512 en 512 bytes hace miles. Un nombre normal de 8.3 se pregunta ahora directamente: con 1.000 archivos en la carpeta, de 0,20 a unos 0,02 ms por lectura (en el ordenador de desarrollo), haya los que haya.
- **Un archivo de más de 2 GB en la carpeta compartida no se toca.** DOS no llega a tanto, y su tamaño recortado a 32 bits hacía que una escritura cerca de ese final falso fuera a parar al final de verdad. Ahora se le dice que no se puede.

## Pruebas

`fuzz_maquinas_1233`; `test_pc_red_1205` (los nombres directos dan lo mismo que la carpeta leída, y no dependen de cuántos archivos haya).

## Archivos protegidos

No toca ninguno.
