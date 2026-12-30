# Parche 1424: el motor gasta un tercio menos, y las tildes

<!-- SOMA_1424_NEOGEO_RAPIDO -->

Va encima del 1423. Sale de mirar el motor con su propio perfilador (1419).

## Lo que gastaba y lo que gasta

Parte del procesador en cada cuadro, andando por los niveles de «El faro dormido»:

| Nivel | Antes | Ahora |
|---|---|---|
| La playa (con ondas en el mar) | 56 % | 33 % |
| El pinar | 52 % | 32 % |
| La cueva | 38 % | 21 % |
| El faro (el más cargado) | 66 % | 45 % |
| Tenazón | 49 % | 29 % |

## Qué ha cambiado

- `pinta()` y `pinta_encogido()` están en ensamblador. Son lo que más se llama.
- Los planos solo vuelven a escribir sus 21 tiras si se han movido.
- El marcador solo se escribe cuando cambia un número. Antes dividía entre diez catorce veces por cuadro.
- Los choques entre dos actores se comparan en el sitio, sin llamar a `tocan()` con ocho números.
- Los objetos del nivel que tienen que aparecer se miran de cuatro en cuatro, y los que se han alejado, uno de cada ocho cuadros.
- Los actores se pintan en una pasada y no en tres.
- Con ondas y sin cielo, el temporizador de línea no empieza a avisar hasta la primera línea con ondas.

## De paso

Quien iba encima de una plataforma resbalaba dos puntos cada vez que ella daba la vuelta. Ya no.

## Las tildes

En NeoScript, `"Puñetazo"` se escribe tal cual: el compilador pasa las letras con tilde a las de la consola. Los nombres de archivo siguen como se escriben.
Los textos de las plantillas de lucha y de puzle ya las llevan.

## Las partidas grabadas

Al cambiar cuándo aparecen los objetos, las partidas de «El faro dormido» dejaron de valer. Están hechas otra vez con el explorador.

## Pruebas

`tests/test_ng_1424.c`: lo que deja `pinta()` en la memoria de vídeo (normal, en espejo, boca abajo, recortada por los dos lados y encogida), las letras con
tilde, el marcador que no se escribe si no cambia, y un tope de procesador para cada nivel del juego de muestra.
