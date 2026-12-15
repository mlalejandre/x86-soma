# Parche 815: `escritorio latencia` dice qué tecla o clic causó un parón

Marca: `SOMA_815_RESTO_DESDE`.

## Qué pasaba

En el OptiPlex 5090, `escritorio latencia` dio una vuelta de **17 391 ms**:

> el resto (…) 17358 ms (sobre todo la espera del final, 17309 ms)

«La espera del final» (811) es el último tramo de la vuelta. Recoge todo lo que salta directamente al principio de la vuelta
siguiente (`continue`), y así terminan casi todas las teclas y clics que atiende una aplicación. El parón fue, por tanto, una tecla
o un clic que una aplicación tardó 17 s en atender en el hilo del escritorio. No se sabía cuál.

## Qué cambia

- Cada tramo apunta **de qué marca venía** y **qué aplicación estaba delante al empezar** (antes, la de delante al acabar, que
  tras abrir o cerrar una ventana ya era otra).
- Cada vuelta apunta **la última tecla** y **el último clic**, con la aplicación que los recibió.
- `escritorio latencia` lo añade al tramo más largo de la vuelta más lenta:

  `(sobre todo la espera del final, 17309 ms, con Juegos delante; venía de el ratón; hubo un clic en Juegos)`

  o, con una tecla: `…; venía de el teclado; la última tecla: Intro en Terminal`. Sin ventana delante lo dice así.
- El texto de `escritorio latencia` cabe en 1024 caracteres (eran 512).

## Para qué

La próxima vez que salga un parón largo, la línea dirá qué aplicación fue y si fue una tecla o un clic. Es lo que falta para
arreglarlo: llevar ese trabajo a un hilo o hacer que ceda la CPU.

## Prueba

`tests/test_resto_desde_815.py` (en `make test`): de dónde venía el tramo, la aplicación al empezarlo, la última tecla y el último
clic, que cada vuelta empieza limpia y el texto de `escritorio latencia`.
