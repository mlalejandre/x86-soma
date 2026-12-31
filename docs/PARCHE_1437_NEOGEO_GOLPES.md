# Parche 1437: el editor de golpes

<!-- SOMA_1437_NEOGEO_GOLPES -->

Va encima del 1436. Hasta ahora, los golpes de la plantilla de lucha eran una tabla dentro de 500 líneas de código. Ahora se hacen en el estudio, sin programar, y
cada luchador lleva los suyos.

## En el estudio

Hay un comportamiento más, **luchador**, y con él la pestaña **Golpes**: la lista de golpes, sus dibujos en una línea de tiempo, sus cajas, y con qué botón y qué
direcciones se hace, cuánto quita, cómo se para, con cuáles se encadena y qué lanza. Dice en qué cuadro pega y quién queda libre antes, y avisa si un golpe
deja al otro sin salida aunque se cubra. **Entrenar** lo prueba contra uno que no se defiende. Está explicado en `docs/NEOGEO_ESTUDIO.md`.

En *Animaciones*, las de un luchador se llaman por lo que son: Agachado, Se cubre, Sale volando, Lo celebra.

## En los archivos

Una línea `movimiento NOMBRE: boton=A dibujos=8*4,9*4 dano=6 ...` por golpe, hasta 16 por luchador y 24 dibujos por golpe. Los campos están en `motor/LEEME.txt`.
Lo que esté mal se dice con su línea. En el informe salen los golpes que no pegan y los que no pueden salir porque otro se hace igual.

## El motor de lucha

`motor/lucha.ns` es un juego de lucha entero que no sabe nada de ningún luchador: elegir (hasta ocho), asaltos, marcador, la máquina, dos jugadores, entrenar y
cambiar de escenario. El programa de la plantilla se queda en `duelo("DUELO EN EL MUELLE")`. De lo que hace:

- Las direcciones se buscan en las ocho últimas, y tienen que ser recientes. Primero se miran los golpes que piden más.
- A+B sale aunque uno de los dos botones llegue unos cuadros más tarde.
- Un golpe que da se puede cortar con los que diga su `sigue`. A los siete seguidos, el otro sale volando y se acaba la serie.
- Cubrirse aturde tres cuartas partes de lo que aturde el golpe.
- La máquina elige entre los golpes que llegan a esa distancia, según sus cajas, y cada combate que ganas se cubre más y encadena más.

## En la plantilla

Marina y Roque conservan sus golpes y estrenan uno con direcciones cada uno: la gaviota (adelante, abajo, adelante y A), que sube, y la embestida (atrás, adelante y
B). El puñetazo se encadena con la patada, y la patada con la ola. La ola y la chispa son personajes, así que se dibujan y se cambian como los demás.

Un juego hecho antes con la plantilla de lucha sigue como estaba: lleva su propio código.

## Pruebas

`tests/test_ng_1437.c` juega en la consola emulada cada tipo de golpe, y maneja la pestaña: campos, menús, dibujos, cajas, añadir, copiar, cambiar el nombre,
quitar, deshacer y entrenar. La 1423 y la 1428 juegan la plantilla nueva.

## Sin verificar

El equilibrio entre los dos luchadores y lo difícil que se pone la máquina: hay que jugarlo.
