# Parche 952: los textos de las ventanas, con sus tildes

<!-- SOMA_952_TILDES -->

Al recorrer las aplicaciones una por una, muchas mezclaban textos con tildes y sin ellas en la misma ventana. Venía de cuando la letra del
sistema era de mapa de bits y no las tenía.

## Qué se ha tocado y qué no

- **Sí:** lo que se dibuja en una ventana, los avisos y los mensajes de error que acaban en ellos.
- **No:** los nombres de las órdenes (`montaje anade`), las palabras que se reconocen al escribir, las claves de los archivos (`.montaje`),
  los nombres de las carpetas que crea «Organizar por categorías», lo que se le pide al modelo de lenguaje y el registro del sistema.
- En Archivos, las categorías tienen ahora un nombre para verse (`cat_ver`) y otro para la carpeta (`cat_name`, igual que antes).

## Pruebas

`test_tildes_952.py` recorre `src/apps` y `src/ui`, saca los textos que van directos a las funciones de dibujo (1629) y busca palabras que
siempre llevan tilde. No mira las ambiguas («esta», «solo», «como»).
