# Parche 811: `escritorio latencia` dice qué hay dentro de «el resto»

Marca: `SOMA_811_RESTO_DONDE`.

## Qué pasaba

Desde el 806, `escritorio latencia` reparte la vuelta más lenta del escritorio en partes: esperar al agente, esperar a otro hilo,
dormir, recomponer, pintar ventanas y volcar. Lo que no es nada de eso salía junto como «el resto (teclado, ratón, tics de las
aplicaciones)». En QEMU, abriendo el navegador, la vuelta más lenta fue de 212 ms y 168 eran «el resto»: no se sabía de quién.

## Qué cambia

- El bucle del escritorio (`src/ui/gui.c`) tiene 33 marcas con nombre (`VRM("...")`): el servicio de SOMA, cada grupo de tics de
  las aplicaciones (Contactos, Wikipedia, Partituras, Compresor, Montaje, Presentaciones, la Juegoteca, Documentos...), las órdenes
  del Terminal, el fondo y el dock, el latido, el ratón, el teclado y la espera del final.
- Cada marca mide lo que pasó desde la anterior **quitando lo que ya cuentan las otras partes** (recomponer, pintar, volcar,
  dormir, esperar turnos). Así un tramo que solo recompuso no se lleva la culpa: queda el trabajo propio de ese tramo.
- De la vuelta más lenta se guarda el tramo más largo y la aplicación que estaba delante. `escritorio latencia` lo dice:

  `el resto (...) 31 ms (sobre todo ceder la CPU tras el latido (otro hilo la tuvo), 29 ms, con Navegador delante)`

  (medido en QEMU abriendo `navegador about:blank`).

- Arreglo de paso: al empezar `escritorio medir` se ponía a cero el contador del volcado, pero no su punto de partida en la vuelta;
  esa vuelta podía salir con un volcado enorme (la resta daba la vuelta). Ahora se ponen a cero los dos.

- Otro arreglo, encontrado con las propias marcas: con el navegador delante, la vuelta más lenta decía «el latido, 29 ms». Era la
  pausa que el escritorio hace a propósito tras un fotograma caro para dejar CPU a la página que carga (`her_duerme_atento`,
  SOMA_405): dormía con `thread_sleep` directo y no se contaba como dormir. Ahora pasa por `her_duerme`, así que sale como
  «durmiendo» en `escritorio latencia` y tampoco se cuenta como trabajo del núcleo 0 en `escritorio medir`.

- Lo que quedaba (29 ms con el navegador abriendo una página) es el `thread_yield` tras el latido: el escritorio cede el núcleo
  y otro hilo de ese núcleo (el que carga la página) lo tiene hasta 29 ms antes de que el escritorio vuelva. Sale como «ceder la
  CPU tras el latido (otro hilo la tuvo)». Es la pista para un parche siguiente: no es trabajo del escritorio, pero el ratón
  espera ese rato.
- El latido completo se reparte también por dentro: decidir, recomponer, volcar y copias de referencia (33 marcas en total).

## Coste

Una lectura del TSC y una suma de 6 contadores por marca: 28 por vuelta, menos de un microsegundo.

## Cómo usarlo

En el equipo real, cuando el escritorio se note parado: `escritorio latencia`. Si la parte grande es «el resto», el tramo dice
dónde mirar; si es «esperando al agente» u «otro hilo», el 809 dice quién (`make donde DIR=0x...`).

## Prueba

`tests/test_resto_811.py` (en `make test`): las marcas en el bucle, que cada tic quede entre dos marcas, que no se cuente dos veces,
el texto de `escritorio latencia` y el arreglo del volcado.
