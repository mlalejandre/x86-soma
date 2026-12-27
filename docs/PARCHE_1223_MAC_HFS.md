# Parche 1223: los discos de los Mac (HFS)

<!-- SOMA_1223_MAC_HFS -->

Va encima del 1222. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

Es la pieza con la que la ventana de SOMA MAC creará discos duros y compartirá archivos. Tres cosas:

- **Hacer un volumen HFS**, vacío o con carpetas y archivos, de 400 KB a 2 GB.
- **Enseñárselo al Mac sin copiarlo entero**: la cabecera y los árboles, en memoria; el contenido, de los archivos de SOMA según se lee; y lo que escriba el Mac, aparte.
- **Leer un volumen**, el nuestro o cualquiera, para sacar sus archivos, también si están partidos en muchos trozos.

Los archivos de Mac tienen dos partes, datos y recursos. Fuera viajan en MacBinary (`.bin`): al entrar se abren solos, y al salir se hacen si el archivo tiene recursos.

## Límites

- Los nombres, de 31 letras como mucho. Los acentos se quitan al entrar en el Mac: su orden es una tabla propia, y con otro orden no encontraría el archivo.
- Hasta unos 3.500 archivos por volumen hecho aquí.

## Comprobado

- `tests/test_mac_hfs_1223.c`, en `make test`: un volumen con carpetas, archivos vacíos y grandes, vuelto a leer byte a byte; 1.400 archivos en una carpeta; lo que se escribe encima; nombres; MacBinary; y 4.000 discos estropeados al azar.
- Con las **hfsutils** (un programa ajeno, si está instalado): leen nuestros volúmenes, meten y borran archivos en ellos, y nosotros leemos uno suyo con un archivo partido.
- **Sin probar**: que lo monte un Mac de verdad.

## Archivos protegidos

No toca ninguno.
