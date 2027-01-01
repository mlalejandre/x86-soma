# Parche 1619: probar la gráfica con una sola orden

<!-- SOMA_1619_BANCO_INTEL -->

Va encima del 1618.

Los parches 1614, 1616 y 1617 usan la gráfica del T480s y vienen apagados, porque no se han probado en el portátil. En vez de encenderlos y mirarlos uno a uno:

```
escritorio banco intel
```

Tarda unos cuatro minutos, sin tocar nada. Por orden:

1. Mide las siete escenas del escritorio **sin** la gráfica.
2. Enciende el cambio de búfer y el puntero. Cada uno pasa su autoprueba. Si alguno no puede, dice por qué y sigue.
3. Mide las siete escenas **con** lo que se haya encendido.
4. Compara la pantalla con el dibujo. Tiene que dar 0 puntos distintos.
5. Enciende el plano y estira cuatro segundos una imagen que se mueve: un tablero azul que se desliza, con una raya blanca y un marco verde. El marco tiene que llegar a los bordes, y la raya no debe verse partida.
6. Dice si el panel se ha quedado sin datos alguna vez, lee los registros de la gráfica y lo deja todo como estaba.

El informe queda en `BANCO.TXT` y `GRAFICA.TXT`, como siempre. Se guarda también **antes** de encender cada pieza: si el equipo se colgara, dice en cuál fue.

`pantalla controlador` tiene ahora sitio para todo lo que cuenta.

## Pruebas

`tests/prueba_banco_intel_1619.py`, en QEMU con la tarjeta Bochs portándose como la Intel: las dos pasadas enteras, lo que esa tarjeta no tiene, y todo como estaba al acabar.
