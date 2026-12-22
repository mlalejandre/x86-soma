# Parche 975: escribir en los campos sin perder letras

<!-- SOMA_975_RETOQUES -->

## La letra perdida

Al pulsar en un campo se marca dónde podría empezar una selección, por si se arrastra. Esa marca se quedaba puesta al soltar. La primera letra movía el cursor, y desde ahí la letra contaba como seleccionada: la segunda la sustituía. Ahora escribir borra la marca.

## Las fuentes

El navegador aplicaba primero `font` y al final la familia, aunque la familia fuera de una regla anterior. Por eso `textarea { font: inherit }` seguía con letra de máquina. Ahora se respeta el orden.
