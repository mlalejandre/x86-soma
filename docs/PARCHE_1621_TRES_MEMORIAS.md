# Parche 1621: con la gráfica, arrastrar no cuesta más

<!-- SOMA_1621_TRES_MEMORIAS -->

Va encima del 1620. Arregla lo que enseñó el primer `escritorio banco intel` del T480s ([GRAFICA_T480S.md](GRAFICA_T480S.md)).

## Lo que se vio

Con el cambio de búfer, del ratón a la pantalla se pasaba de 5 ms a 1. Pero al arrastrar el procesador gastaba **7,9 W en vez de 5,7**. SOMA copiaba 320 millones de puntos por segundo en vez de 65: casi la pantalla entera en cada fotograma.

## Por qué

Con tres memorias, a cada una le falta lo que cambió mientras se usaban las otras dos. Eso se vuelca, pero no se ha dibujado. SOMA lo apuntaba también como dibujado, así que el fotograma siguiente lo recomponía, lo daba por nuevo y se lo volvía a sumar a las otras memorias. En unos pocos fotogramas la zona era toda la pantalla.

## Qué cambia

- Lo que le falta a una memoria se vuelca y ya está.
- Si solo se ha movido el puntero y lo lleva la gráfica, no se copia nada ni se cambia de memoria: lo que se ve ya es el dibujo.

Medido en QEMU con un puntero de mentira, en millones de puntos por segundo:

| Escena | Sin la gráfica | Con ella, antes | Con ella, ahora |
|---|---|---|---|
| Arrastrar | 47 | 268 | 53 |
| Arrastrar con transparencia | 47 | 235 | 46 |
| Mover el puntero | 39 | 84 | 58 |

Lo que ahorra en vatios lo tiene que decir el portátil.

## Un fallo peor, en el mismo sitio

`pantalla cambio off` podía dejar el escritorio **parado para siempre**. La orden cedía el turno mientras esperaba al panel, con la llave de la pantalla en la mano. Si en ese momento el escritorio iba a volcar, esperaba la llave sin ceder. Ahora cede. También se apunta lo que cambia después de elegir la memoria, no antes, por si otro hilo pinta durante la espera.

## Pruebas

- `tests/prueba_banco_intel_1619.py` (QEMU) compara los puntos copiados con la gráfica y sin ella, y enciende y apaga el cambio de búfer doce veces con una ventana abierta.
- `tests/test_tres_memorias_1621.py` comprueba en un segundo que las tres cosas siguen en su sitio.
