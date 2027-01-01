# Parche 1626: la vista de Modelado 3D, en varios núcleos

<!-- SOMA_1626_MODELADO_RAPIDO -->

Va encima del 1625. Era el siguiente paso de la fase G de [GRAFICA_PLAN.md](GRAFICA_PLAN.md): llevar Modelado 3D a la gráfica. **Hechas las cuentas, no compensa**, y el mismo trabajo se ha hecho en el procesador.

## Por qué no la gráfica

La ventana necesita de vuelta en el procesador la imagen, la profundidad y qué objeto hay en cada punto: para la rejilla, el contorno del elegido y el ratón. Son 10 bytes por punto, 12 MB en una vista de 1300x900. Traerlos cuesta casi lo que se ahorra.

## Qué cambia

- Los triángulos se preparan una vez y se pintan juntos, repartidos entre los núcleos por franjas de 16 filas.
- El fondo también se reparte.
- El contorno naranja se busca solo alrededor del objeto elegido. Antes se miraba toda la vista.

Medido en el PC con 40 piezas y una vista de 1300x900:

| | Por fotograma |
|---|---|
| Antes | 12,8 ms |
| Ahora, con un núcleo | 7,8 ms |
| Ahora, la parte más larga de cuatro | 1,6 ms |

La imagen es la misma, punto a punto.

## Pruebas

`tests/test_m3d_813.c`: la vista repartida en 3 y en 7 partes da la misma imagen, la misma profundidad y los mismos objetos que en una, en 24 posiciones de cámara y con más triángulos de los que caben en una tanda. Además se ha comparado con el código anterior en 60 posiciones, sin una diferencia.
