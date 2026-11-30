# Parche 404 · Fluidez: gráficas correctas y sin tirones

**Hace falta `make`.** Requiere el 403.

```
python3 parche_404_grafica_fluida.py
python3 parche_404_grafica_fluida.py --comprobar
```

## Cómo lo medí

En QEMU (1 núcleo, sin KVM), con la orden `rendimiento` (396) y el ratón moviéndose sin parar durante 10 s por el driver
de pruebas, y `orbe` para el coste de cada parte del fotograma:

| Escenario | fps con movimiento | p95 entre fotogramas | ratón → pantalla (máx.) |
|---|---|---|---|
| Escritorio en reposo | 66 | 33 ms | 1 ms |
| Calculadora, `sin(x)` en [−1000, 1000], ratón sobre la gráfica, **antes** | 42 | 58 ms | 28 ms |
| Lo mismo, **después** | 55 | 55 ms | 5 ms |

Una medida temporal dentro de la Calculadora dio que cada movimiento sobre la gráfica la repintaba entera
(`pinta_curvas`: 13-17 ms), y que muestrear 299 puntos cuesta 7 ms (22 ms con el triple).

## Tres arreglos

**1. La gráfica salía mal (aliasing).** `sin(x)` en [−1000, 1000] tiene 318 periodos. La Calculadora tomaba 1 muestra cada
2 píxeles (~330 para 2000 unidades, una cada ~6, casi un periodo) y las muestras dibujaban una onda falsa de unos 20
periodos. Ahora, con la vista quieta, toma 3 muestras por píxel (hasta 4800). Donde hay más muestras que píxeles, cada
columna dibuja la **banda** que recorre la curva y la une con la anterior con una línea suavizada. Sigue cortando en las
asíntotas: una columna con valores muy por encima y muy por debajo no se pinta, y tampoco el salto entre columnas.

**2. Mover el ratón repintaba la gráfica entera.** La rejilla, las etiquetas y las curvas se pintan ahora en una imagen
aparte (`fb_target_begin`) y solo se rehacen si cambian la vista, las muestras o el tamaño. En cada movimiento se copia la
imagen (`fb_blit`) y encima se pintan la leyenda, la línea guía y los puntos.

Mientras se arrastra o se hace zoom (y 350 ms después) se muestrea como antes, 1 cada 2 píxeles: es lo que da la respuesta
rápida. Al parar, el `tick` de la Calculadora pide repintar y se afina.

**3. El escritorio dormía de más.** Desde el 190, tras cada fotograma completo el bucle dormía tanto como había tardado el
fotograma. Lo que limita la CPU del escritorio es el periodo entre fotogramas (155, 164: 4 veces el coste con un núcleo),
así que ese sueño solo retrasaba el ratón y las teclas: un fotograma de 30 ms dejaba la pantalla quieta 60 ms. Ahora solo
duerme si el fotograma no cabe en su periodo, que es el caso que arreglaba el 190 (fotogramas encadenados y el
vigilante).

## Lo que queda (no es un bloqueo)

Con una ventana abierta y **un solo núcleo**, el fondo (el orbe) se recompone cada «4 × lo que cuesta un fotograma» (~68 ms en
QEMU). Por eso `rendimiento` sigue contando huecos de más de 50 ms aunque el ratón vaya fino. Es el presupuesto de CPU del
155/164 (con varios núcleos es 2 ×). Lo que cuesta ahora es el orbe (cintas ~5 ms) y el volcado (~3 ms).

## Pruebas

- `tests/test_graf_376.c` (en `make ci`): parada la vista hay varias muestras por píxel; `sin(x)` en [−1000, 1000] cubre su
  banda en más del 80 % de las columnas; mover el ratón sobre la gráfica no rehace la imagen; con el zoom baja a 1 muestra
  cada 2 píxeles y al parar se afina sola.
- `test_calc_373` y `test_graf_376` definen `fb_target_begin/end` sobre su pantalla de mentira, como `test_docgui_368`.
