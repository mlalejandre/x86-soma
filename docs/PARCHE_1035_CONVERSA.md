# Parche 1035: hablar con SOMA en el navegador: la respuesta se ve mientras la escribe

<!-- SOMA_1035_CONVERSA -->

## Qué pasaba

Al preguntar algo sobre una página, el panel decía «Pensando…» y se quedaba así hasta que el modelo acababa de escribir. No se podía parar, cada pregunta empezaba de cero y no había forma de volver a leer lo de arriba: el panel solo enseñaba el final.

En los modos asistido y autónomo pasaba lo mismo en cada paso, y «Parar» no hacía nada hasta que el modelo contestaba.

## Qué cambia

| | Antes | Ahora |
|---|---|---|
| La respuesta | Al acabar | Según se escribe, con los segundos que lleva |
| Parar | No se podía | El botón de enviar pasa a ser el de parar; también Esc |
| Seguir preguntando | Cada pregunta, suelta | Lleva las cuatro anteriores sobre esa página |
| Leer lo de arriba | No se podía | Rueda sobre el panel, con barra |
| Copiar | No se podía | Un botón en cada respuesta |
| Negritas y listas del modelo | Con asteriscos | Limpias, con puntos |
| Un paso en autónomo | Hasta que el modelo acaba | Hasta que la acción está entera |

El texto de la página va siempre al principio de la petición y no cambia de una pregunta a la siguiente. El motor local y los servidores que guardan el principio de la petición no tienen que volver a leerlo.

## Comprobado

- `test_conversa_1035.c`: 400 textos al azar que llegan a trozos quedan partidos igual que si llegaran de una vez. Con ASan y UBSan.
- `prueba_conversa_1035.py`, en QEMU, contra un modelo de mentira que escribe a ritmo de modelo: la respuesta se ve mientras llega, parar la corta, la segunda pregunta lleva la conversación y en autónomo pulsa el enlace sin esperar al resto de lo que el modelo escribe. Con la máquina muy cargada falló dos veces de once porque la página aún no estaba lista al teclear; desde entonces espera más.
- Desplazar la página mientras el modelo escribe va igual que sin él: 32 fotogramas por segundo frente a 28, en QEMU sin aceleración y con otra compilación en marcha.

## Límites

- No está probado con un modelo de verdad, solo con el de mentira.
- El texto de las respuestas no se puede seleccionar con el ratón; se copia entero.
