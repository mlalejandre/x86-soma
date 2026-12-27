# Parche 1232: copiar muchos archivos no se frena, y un error del pendrive no hace desaparecer otros

<!-- SOMA_1232_EXFAT_AL_DIA -->

Va encima del 1231. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Cuarto de la serie de estabilidad. Los dos asuntos salieron al pasar el `conctest` nuevo ([1231](PARCHE_1231_CONCTEST_UNIDADES.md)).

## Cada archivo nuevo obligaba a releer la carpeta

Desde el 893, SOMA guarda de cada carpeta de Mi unidad un índice de sus nombres. Crear, borrar o renombrar algo dejaba sin valor los índices de **todas** las carpetas, y la siguiente búsqueda los rehacía. Copiar muchos archivos a una carpeta era cada vez más lento, y escribir cualquier cosa en otro sitio (el historial del navegador, una ficha) hacía recorrer otra vez la carpeta de las ROM, con el cerrojo de las unidades tomado: los demás hilos, esperando.

Ahora el índice se pone al día con lo que cambia, y recuerda hasta dónde está llena la carpeta para no buscar sitio desde el principio. Medido en el ordenador de desarrollo, con el disco en memoria (solo el trabajo de la CPU):

| | Antes | Ahora |
|---|---|---|
| Crear cada uno de los 1.000 primeros archivos de una carpeta | 0,17 ms | 0,004 ms |
| Crear del 5.000 al 6.000 | 1,92 ms | 0,004 ms |
| Escribir en otra carpeta y buscar en la grande | 1,58 ms | 0,007 ms |
| Borrar | 1,49 ms | 0,004 ms |

El índice de una carpeta que se borra se suelta en el momento. Antes quedaba guardado hasta que hacía falta su sitio (hay 64): no era una fuga, pero lo parecía.

## Un error de escritura podía esconder otros archivos

Si el pendrive fallaba, o se sacaba, justo mientras se apuntaba un archivo en su carpeta:

- **Podía quedar media ficha**, y el siguiente archivo que se guardara detrás se escribía bien pero **no aparecía en la carpeta** al volver a montarla. Pasaba en silencio. Ahora la ficha se escribe de atrás adelante, de modo que hasta el último paso no hay nada; al leer, una ficha a medias se salta a ella sola y no a lo que venga detrás, así que **los archivos escondidos por este fallo en un pendrive vuelven a verse**; y no se deja una marca de «fin de carpeta» delante de algo.
- **Al renombrar podían quedar dos nombres para los mismos datos.** Borrar uno daba por libre el sitio del otro, y lo siguiente que se guardara lo pisaba. Ahora, si no se puede quitar el nombre viejo, se quita el nuevo.

## Pruebas

`test_exfat_aldia_1232`: 60 series de 700 operaciones al azar comparando el índice con el disco leído de nuevo, un tercio de ellas con errores de escritura; un corte en cada escritura posible de crear y de renombrar (364 casos; con el código de antes falla); 6.000 archivos en una carpeta; y la memoria, que se devuelve entera. `test_exfat_indice_893` exigía que el índice se rehiciera muchas veces: ahora, que se rehaga pocas.

## Archivos protegidos

No toca ninguno.
