# Parche 1614: cambio de búfer en la gráfica Intel

<!-- SOMA_1614_INTEL_CAMBIO -->

Va encima del 1613. Es el primer paso de la fase E de [GRAFICA_PLAN.md](GRAFICA_PLAN.md) y lo primero que SOMA le pide a la gráfica del T480s. **No se ha probado en el portátil: viene apagado y se enciende a mano.**

## Qué hace

Hasta ahora SOMA copiaba cada fotograma en la misma memoria que el panel estaba leyendo, y al moverse algo deprisa se veía cortado. Con esto hay **tres memorias**. Cada fotograma se copia entero en una que no se ve, y después se le dice a la gráfica que la enseñe. El cambio lo hace ella entre un refresco y el siguiente: nunca se ve un fotograma a medias, ni en el escritorio, ni en un juego, ni en un vídeo.

Son tres y no dos para no esperar nunca: una se ve, otra está pedida y la tercera está libre.

SOMA sigue dibujando con el procesador. Esto no hace los juegos más rápidos: quita los cortes y las esperas al panel.

## Qué toca de la gráfica

Un registro, `PLANE_SURF`: qué memoria enseñar. Y, si hace falta, las entradas vacías de su tabla de direcciones para las dos memorias nuevas. Ni modos, ni relojes, ni el panel, ni el motor 3D.

## Las precauciones

- En el arranque solo mira. No escribe nada hasta que se enciende.
- Solo sigue si la gráfica está como en el informe del T480s: una pantalla, un plano, imagen lineal de 32 bits, sin compresión ni autorrefresco del panel. Con un monitor conectado, no se usa.
- Las tres memorias acaban antes de los 8 MiB finales de la zona reservada, que son de la propia gráfica.
- Si la tabla apunta a otra cosa en ese sitio, no la toca y lo dice.
- Antes de usarlo pone la misma imagen en las tres, las pide una a una y comprueba que el panel obedece. Si no, vuelve a la primera.
- Si hay un pánico, vuelve a la primera antes de escribir el mensaje.

## Órdenes

| Orden | Qué hace |
|---|---|
| `pantalla cambio prueba` | Lo enciende 20 segundos y vuelve solo |
| `pantalla cambio on`, `off` | Lo enciende o lo apaga hasta reiniciar |
| `pantalla controlador` | Dice si está en uso y, si no se ha podido, por qué |
| `pantalla cambio comprueba` | Compara la pantalla con el dibujo; tiene que dar 0 |

`soma.cambio=off` en el arranque lo quita del todo.

Con la escala de Ajustes, los filtros o la lupa de accesibilidad se sigue volcando como antes. A 2560x1440 no caben tres pantallas en 32 MiB.

## Para otras gráficas

La interfaz del 1602 (`src/drivers/pantalla_ctl.h`) gana tres funciones opcionales: la tercera memoria, cuál se ve ahora y la prueba. Un controlador nuevo solo tiene que rellenarlas.

## Pruebas

- `tests/test_intel_cambio_1614.c`: una gráfica simulada con los valores del T480s. Comprueba 24 situaciones en las que tiene que negarse sin escribir nada, un panel que no obedece, y 30 000 fotogramas a cualquier ritmo: nunca escribe en la memoria que se ve ni en la pedida.
- `tests/prueba_intel_cambio_1614.py`, en QEMU: la tarjeta Bochs portándose como la Intel. Con ventanas, arrastres y transparencia, la pantalla es siempre igual que el dibujo y no se espera ni una vez. La prueba de 20 segundos acaba sola, también si se pone la escala a mitad.
- `tests/prueba_cambio_1602.py` fallaba a veces por el aviso del banco, que seguía en pantalla durante las fotos. Ya no lo cuenta.

## Las fuentes en el disco

Los controladores de pantalla ceden su sitio en el respaldo de las fuentes del disco (`SRCFS_LOW_PRIORITY`, en `ejecutar.py`). Con ellos, `core/mem.c` se quedaba fuera. El arranque lleva siempre todas las fuentes.
