# Parche 1613: pasear el puntero no repinta la ventana

<!-- SOMA_1613_RATON_QUIETO -->

Va encima del 1612. Sale del segundo `BANCO.TXT` del T480s.

## Qué pasaba

El escritorio solo pinta una aplicación cuando esta avisa de que ha cambiado. Ocho de ellas avisaban con **cada movimiento del ratón**, cambiara algo o no: Archivos, Bloc de notas, Imágenes, PDF, Ajustes, Programar, Maquetador y YouTube. Con el puntero paseando por encima, la ventana se pintaba entera y el escritorio se recomponía en cada latido.

## Qué cambia

Avisan solo si hay algo que repintar, o si hay un botón pulsado, recién soltado, o la rueda (`src/apps/raton_quieto.h`).

En QEMU, seis segundos de paseo dentro de una fila de Archivos:

| | Antes | Ahora |
|---|---|---|
| Núcleo 0 ocupado por el escritorio | 12,6 % | 6,0 % |
| Recomposiciones completas | 120 | 6 |
| Veces que se pinta Archivos | 120 | 0 |

La escena 4 de `escritorio banco` no mejora: allí el puntero cruza las filas muy deprisa y el resaltado cambia de verdad en casi cada movimiento.

La Terminal sigue pintándose al mover el ratón por encima: la arregla el [1615](PARCHE_1615_TERMINAL_QUIETA.md).

## El banco lee siempre la gráfica

`escritorio banco` a secas no pasaba la sonda, y en el pendrive se quedaba el `GRAFICA.TXT` de la vez anterior. Ahora la pasa siempre, como `escritorio banco compara`.

También se ha corregido cómo lleva el ratón. Calculaba cada paso sin contar lo que el escritorio aún no había leído, y si este tardaba más de 16 ms, el puntero se pasaba de largo.

## Las medidas del T480s

El segundo informe del portátil, ya con los 1609 a 1612, está en [GRAFICA_T480S.md](GRAFICA_T480S.md).

## Pruebas

- `tests/test_raton_quieto_1613.py`: las ocho aplicaciones y la cuenta de cuándo avisar.
- `tests/prueba_raton_quieto_1613.py`, en QEMU: el paseo de la tabla, y que al pasar de un botón a otro sí se repinta. Comparando la ventana en 24 posiciones del puntero, sale igual punto a punto que antes.
