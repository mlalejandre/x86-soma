# Parche 1433: el Deconstructor sigue las direcciones cortas del 68000

<!-- SOMA_1433_DECO_CORTOS -->

Va encima del 1432. Vale para la Neo Geo, la Mega Drive y el 32X.

El 68000 puede escribir una dirección en 16 bits, `jsr ($0400).w`, si está en los primeros 32 KB. El Deconstructor la dejaba como un número: no la seguía, así
que lo de allí salía como datos si no se había ejecutado al jugar, y no llevaba etiqueta, así que al mover el código la llamada se quedaba apuntando al
sitio de antes.

Ahora sale `jsr (L_000400).w`, y lo que hay en esa dirección se desensambla. En un juego de los que hace el estudio, el Deconstructor pasa de 5600
instrucciones a 6643, y las 349 llamadas cortas llevan su etiqueta.

Al volver a montar, si la etiqueta se ha ido más allá de `$7FFF`, da un error que dice que pongas `.l`. Antes habría montado una dirección equivocada.

Una carpeta ya hecha se monta igual que antes. Para que salga con las etiquetas nuevas hay que deconstruir el juego otra vez.

## Pruebas

`tests/test_deco_1433.c`: desensamblar y ensamblar cada caso, y el error. Las pruebas del Deconstructor de las tres consolas siguen comprobando que la
carpeta da la misma ROM.
