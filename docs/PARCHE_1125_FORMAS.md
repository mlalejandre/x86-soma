# SOMA_1125_FORMAS - las webs grandes, más ágiles, y los mapas de Google enteros

Sale del encargo «busca el hotel más barato en Sevilla para dos personas del 15 al 17 de enero», ya de principio a fin en trivago.es: la lista tardaba medio minuto en contestar y el mapa tenía losas en blanco.

## Las formas de los objetos

Un objeto de JavaScript guarda sus valores en fila, y aparte, compartida con los demás que son como él, su forma: los nombres de las propiedades y su orden. Con eso, `o.x` en un bucle no busca nada: si la forma es la de la última
vez, el valor está en el mismo sitio. Cada propiedad que se añade lleva de una forma a otra, y esas transiciones se apuntaban para siempre.

Los objetos que se usan de diccionario (`lista[id] = algo`) hacen una forma nueva por cada nombre distinto. Con 60.000 había un tope, y a partir de ahí cada objeto nuevo se llevaba una forma para él solo. En la lista de trivago.es,
677.000 de 1.030.000 objetos estaban así: su tabla de nombres repetida, ninguna lectura con atajo y todo eso por recorrer en cada recogida de memoria.

Ahora las transiciones no sujetan a la forma de llegada. Al recoger, `js_formas_poda` borra las que no ha marcado nadie, y la cuenta es de las que de verdad se usan. Una forma sí sujeta a la forma de la que viene, para que los
objetos que se hagan después sigan el mismo camino.

La misma página, grabada (`BANCO_GRABA`) y repetida sin red, dos veces cada una:

| | Procesador | Reloj | Recogiendo |
|---|---|---|---|
| 1124 | 54,0 s y 50,4 s | 37,2 s y 35,1 s | 18,5 s y 16,7 s |
| 1125 | 23,0 s y 21,0 s | 23,9 s y 23,4 s | 4,2 s y 3,2 s |

Los tiempos son de la máquina de pruebas, con otras cosas en marcha, e incluyen doce segundos de espera fija por el reloj. En el equipo de verdad no se ha medido.

## Los mapas

Google Maps pone sus losas en una capa con `transform: matrix(1, 0, 0, 1, x, y)`. SOMA pinta aparte lo que hay dentro y luego lo vuelca en su sitio; pero al pintarlo volvía a aplicar el recorte de la caja del mapa como si no se
hubiera movido, y se quedaba sin las losas de un lado. Ahora, dentro de lo que se está volcando, lo de fuera ya no recorta (ya se contó al decidir qué trozo hace falta). Y un `matrix` que solo mueve va por el mismo camino que
`translate`, sin capa.

## Las letras

Con `word-break: break-all` SOMA colocaba letra a letra y sumaba anchos ya redondeados: salía un punto de más y el nombre acababa en puntos suspensivos. Ahora la palabra se pone entera si cabe, y si no, se mide desde el principio
del renglón.

## Pruebas

Bloque 1125 de `tests/test_motor_web_959.py`: `formas.html` hace 480.000 formas distintas y comprueba que los objetos dicen lo mismo que en Chrome, también recogiendo cada 3000 y cada 30000 reservas, y que al final quedan menos de
60.000; dos mapas de mentira, por el color de sus puntos; y el corte de palabras. El archivo entero con `HL_GC_STRESS=30000`: 403 bien, 0 mal.

No se ha tocado ningún archivo protegido.
