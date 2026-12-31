# Parche 1344: los objetos de JavaScript ocupan lo que necesitan

<!-- SOMA_1344_MENOS_MEMORIA -->

Va encima del 1343. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Paso 5 de la línea de trabajo: gastar menos memoria en JavaScript.

## Lo que se midió, y lo que cambia del plan

El plan era guardar cada valor en 8 bytes en vez de 16. Antes de empezar se contó en qué se va la memoria en cuatro webs pesadas (fifa, El Corte Inglés, Vimeo y Twitch):

| Qué | Parte |
|---|---|
| Objetos, listas y funciones (sin su contenido) | 28 % |
| El programa ya analizado | 12 % |
| Ámbitos de las funciones | 12 % |
| Texto | 9 % |
| Valores de las propiedades | 9 % |
| Texto de los scripts | 8 % |

**Los valores no eran el problema.** Pasarlos a 8 bytes tocaría unos 2.700 sitios del motor para ganar cerca de un 10 %. Lo que más ocupaba era que todos los objetos medían lo mismo, 112 bytes, aunque la mitad fuera hueco para cosas que solo tienen los mapas o las promesas. Se ha empezado por ahí. Los valores de 8 bytes quedan apuntados por si hacen falta.

## Lo que se ha hecho

- **Cada objeto, con su sitio**: 64 bytes los corrientes, las listas y las funciones del navegador; 80 las funciones de la página; 96 los mapas.
- **Ámbitos**: el de un bloque o una flecha pasa de 128 bytes a 48, y sus variables van detrás, en la misma pieza.
- **Listas y objetos leídos de un JSON** se quedan justos al terminar. Una lista vacía ya no reserva nada.
- El índice de nombres de los ámbitos grandes ocupa la mitad.
- **Se recoge antes**: como recoger ya no para la página (1343), no se dejan acumular hasta 96 MB de basura, sino la mitad de lo vivo o 48 MB.

## Medido

98 webs grabadas, cinco segundos cada una, una sola vez:

| | Antes | Ahora |
|---|---|---|
| JavaScript vivo, en total | 6.716 MB | 5.318 MB (-21 %) |
| Memoria máxima del navegador entero | 23,7 GB | 20,8 GB (-12 %) |
| fifa.com, el navegador entero | 679 MB | 430 MB |
| bancosantander.es | 547 MB | 313 MB |
| Pausas de 16 ms o más | 16 | 16 |
| Procesador | 163 s | 169 s |

No es la mitad que se buscaba. En las cuatro webs pesadas, contando por muestreo, el JavaScript vivo baja un tercio.

El procesador sube un 4 %; otras pruebas corrían a la vez, así que parte puede ser ruido.

## Dos caídas arregladas

- Una función de `classList` llamada con un objeto que no era suyo leía detrás del objeto. Apareció en Vimeo al encogerlos.
- **Una página podía cerrar el navegador** llamando a una función de estilos con `localStorage` como destino. Esto ya pasaba antes.

## Pruebas

- **`tests/web/1344/ajenos.html`**: las 4.946 funciones del navegador que se alcanzan desde una página, llamadas con 33 objetos que no son de los suyos. Así salió la segunda caída. Sin errores en ASan.
- `OBJP=1 sh tools/banco_web/motor.sh`: un motor con basura detrás de cada objeto corto. Quien lea lo que no hay, se nota. La batería entera pasa.
- `tests/web/1344/ocupa.html`: lo que ocupan cien mil objetos de cada clase, para que no vuelva a crecer sin darse cuenta.
- test262, una de cada veinte: ninguna prueba nueva falla.

## Archivos protegidos

Ninguno.
