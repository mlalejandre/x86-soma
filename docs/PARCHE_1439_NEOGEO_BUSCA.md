# Parche 1439: buscar, ir y cambiar nombres en todo el proyecto

<!-- SOMA_1439_NEOGEO_BUSCA -->

Va encima del 1438. En «Crear juegos», el editor de código solo buscaba dentro del archivo abierto. Con un programa repartido en varios, el motor detrás o un juego desmontado
de miles de rutinas, no había forma de saber dónde se hace algo ni quién lo usa.

## Qué hay

Una barra debajo del texto, el botón derecho encima de una palabra y las teclas: **Buscar en todo** (Ctrl+Mayús+F), **Ir a donde se hace** (F12), **Dónde se usa**
(Mayús+F12), **Cambiar el nombre** (F2) y **Volver** (Alt+izquierda). Está explicado en `docs/NEOGEO_ESTUDIO.md`.

## Cómo sabe lo que es cada cosa

`neo_est_idx.inc` lee el programa línea a línea, sin compilarlo, así que vale también con errores o a medias. Apunta funciones con sus parámetros, estructuras con sus
campos, enumerados, constantes, variables, etiquetas del ensamblador y lo que se estrena dentro de cada función. Se rehace solo cuando cambia un archivo.

Para un campo hace falta saber de qué estructura es lo de delante del punto. Lo saca de los tipos escritos y de lo que se asigna: `a = &actores[0]` es un `Actor`, y
`p = b.sig`, lo que diga ese campo. Cuando no puede, lo cuenta y no lo cambia.

Los nombres de los comentarios y de los textos entre comillas no se tocan. Dentro de `asm:` cambian las etiquetas y las variables entre llaves.

## En el editor de código

`codeedit.c` gana lo necesario para manejarlo desde fuera: dónde está el cursor, elegir un trozo, cambiarlo con su deshacer y saber qué letra hay bajo el ratón. Los demás
programas que lo usan siguen igual.

## Pruebas

`tests/test_ng_1439.c`: el índice, veinte saltos, los usos, seis cambios de nombre (campo, variable de fuera, de dentro, parámetro con sus `b=2`, variable dentro del
ensamblador y función), diez que no se dejan, buscar y cambiar en todo, y un repaso de las plantillas: cada nombre que usan se encuentra.
