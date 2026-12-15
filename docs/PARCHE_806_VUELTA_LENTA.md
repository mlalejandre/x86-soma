# Parche 806: en qué se fue la vuelta más larga del escritorio

Marcador: `SOMA_806_VUELTA_LENTA`. En el ThinkPad del autor, `escritorio latencia` dio una vuelta del escritorio de 11.471 ms (y en
otra medida, de 8.944 ms): más de diez segundos sin responder al ratón. Pero solo decía cuánto duró, no en qué se fue.

## Lo que hace

Cada vuelta del escritorio lleva la cuenta (en ciclos del procesador, barata) de en qué se le va el tiempo:

- **esperando al agente**: el agente pidió la pantalla y el escritorio se la cede hasta que acaba (PARCHE 091). Un modelo grande
  pensando puede tenerla segundos;
- **esperando a otro hilo que dibuja**: los documentos que se pintan fuera de pantalla (SOMA_248);
- **durmiendo**;
- **recomponiendo el escritorio** entero;
- **pintando ventanas**, y cuál se llevó más;
- **volcando a la pantalla**;
- **el resto**: el teclado, el ratón, los tics de las aplicaciones, todo lo demás.

De la vuelta más larga desde la última vez que se preguntó se guarda ese desglose. `escritorio latencia` lo dice debajo de la
vuelta más larga:

```
escritorio: vuelta mas larga 53 ms; de 100 ms o mas: 0 de 1066
  la mas larga (70 ms, hace 7 s): durmiendo 7 ms, recomponiendo el escritorio 47 ms, pintando ventanas 9 ms (sobre todo
  Consolas, 9 ms), volcando a la pantalla 3 ms, el resto (teclado, raton, tics de las aplicaciones) 4 ms
```

El desglose mide el total con el mismo reloj que las partes. La primera cifra sale del reloj del sistema, y en QEMU los dos no van
a la par: por eso pueden diferir.

## Para qué

Con esto, la próxima vez que una vuelta dure segundos se sabrá si fue el agente, un documento, una recomposición o una aplicación.
Si sale «el resto», el siguiente paso es dividirlo más.

## Pruebas

- `tests/test_vuelta_806.py`: cada parte se cuenta donde toca y lo pintado dentro de una recomposición no cuenta dos veces.
- En QEMU, `make banco-escritorio` lo enseña al final, y las partes suman el total.
