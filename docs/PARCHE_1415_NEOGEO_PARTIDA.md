# Parche 1415: la partida entera

<!-- SOMA_1415_NEOGEO_PARTIDA -->

Va encima del 1414. El motor de Neo Geo ya puede con un juego completo sin escribir código.

## Qué trae

- Dos jugadores a la vez. El segundo entra con su Start cuando quiera, con su propio personaje o con el mismo en otros colores.
- Título con imagen, menú, opciones (dificultad, idioma, oír la música), récords con tres letras, créditos, pausa y «¿Seguimos?» con cuenta atrás.
- Hasta seis idiomas. Los textos del motor vienen en español, inglés, francés, italiano, portugués y alemán, y se cambian en `textos.txt`.
- Escenas con imagen, música y quién habla, y personajes que hablan en medio de un nivel.
- Puntos de control, muelles, plataformas que se mueven, cajas que se rompen, armas, llaves, puertas y objetos que sueltan los enemigos.
- Seis maneras de atacar para enemigos y jefes, y la barra de vida del jefe.
- Lo que se guarda va a la tarjeta de memoria en la consola y a la memoria de la recreativa en la MVS.

En `motor/`: `partida.ns`, `escenas.ns`, `menus.ns` y `juego.ns`. El generador: `src/apps/neo_tex.inc`.

## Cambia

- Los textos ya no se pasan a mayúsculas: salen con tildes, eñes, «¿» y «¡».
- Una caja se rompe a golpes. Antes se cogía al tocarla.
- Un enemigo sin animación «muere» desaparece siempre. Antes a veces se quedaba y volvía a dar puntos.
- En el código, `puntos` y `vidas` son tablas de dos: `puntos[0]` es el primer jugador.

## Pruebas

`tests/test_ng_1415.c` juega en el emulador cada cosa de estas, incluida la tarjeta de memoria al apagar y encender, y 160 archivos estropeados.

## Lo que no se ha podido comprobar

La tarjeta de memoria se ha probado con la BIOS de SOMA. Con la de SNK y en una consola real, no.
