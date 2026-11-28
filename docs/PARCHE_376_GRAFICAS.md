# Parche 376: gráficas de funciones (Calculadora, motor y orbe)

## En el motor: `grafica(f, x, a, b)`

`grafica(x^2 - 4)`, `grafica(x^3 - 3x, x, -3, 3)`, `grafica([sin(x), cos(x)], x, -pi, pi)` (también `dibuja`, `representa`,
`plot`; sin intervalo, de −10 a 10). Además de lo que hay que dibujar, devuelve el **análisis** de cada función, con los valores
exactos cuando son «bonitos» (enteros, fracciones, raíces, múltiplos de π) y si no con 4 decimales:

- cortes con el eje X (cambios de signo y también los que tocan el eje sin cruzarlo: `x^2`, `|x|`) y con el eje Y;
- máximos y mínimos (ceros de la derivada simbólica donde la función es continua; también picos como `|x|`);
- asíntotas verticales (saltos y polos sin cambio de signo como `1/x^2`, y bordes del dominio como `ln(x)` en 0);
- dominio («solo está definida para x > 0», «entre x = −2 y x = 2») y el límite en ±∞ (asíntota horizontal).

```
grafica(x^4 - 5x^2 + 4) = y = x^4 - 5*x^2 + 4 en [-10, 10]: corta el eje X en x = -2, x = -1, x = 1 y x = 2; corta el eje Y en
  y = 4; máximo en (0, 4); mínimos en (-sqrt(10)/2, -9/4) y (sqrt(10)/2, -9/4).
grafica(tan(x), x, -3, 3) = ... asíntotas verticales en x = -pi/2 y x = pi/2.
```

`mate_muestrea()` da los valores para dibujar (NaN donde no está definida) con las variables y funciones de la sesión
(`g(x) := x^2 - 2x` y luego dibujar `g(x)`); no espera si el motor está ocupado con otro cálculo, para que la ventana no se pare.

## En la Calculadora

- Una `grafica(...)` en el historial se dibuja ahí mismo, con su análisis debajo; un clic la abre en el modo **Gráfica**.
- Modo **Gráfica** (pestaña nueva): hasta 4 funciones separadas por `;` (`x^2 - 4; sin(x)`), cada una con su color y leyenda;
  cuadrícula con etiquetas que se adaptan al zoom; **rueda** para acercar/alejar alrededor del ratón, **arrastrar** para mover,
  botones +, − e Inicio; al pasar el ratón, una guía vertical con los puntos y los valores (`x = −3.34 · y1 = 0.19 · y2 = −0.98`).
  El rango de y se elige sin que los polos aplasten la curva, y en las asíntotas no se pintan rayas verticales.

## Desde el orbe

«Dibuja x² − 4», «dibújame la gráfica de y = x³ − 3x», «representa sin(x) y cos(x)», «traza 1/x desde −5 hasta 5», «dibuja x al
cuadrado menos 4»: el matemático lo resuelve sin modelo, abre la Calculadora con la gráfica y contesta con el análisis.
«Dibuja un gato» o «pinta el salón de azul» siguen yendo a donde iban.

## Pruebas

- `test_graf_agente_376` (41): análisis del motor, muestreo, frases que son y que no son una gráfica, la respuesta del orbe.
- `test_graf_376` (32, con capturas): la gráfica en el historial, el modo Gráfica, varias funciones, zoom, arrastrar, cursor,
  asíntotas sin rayas, abrir desde fuera, errores y funciones de la sesión.
- `make test-aarch64` incluye una gráfica; en QEMU x86 «soma dibuja x^3 − 3x entre −3 y 3» abre la ventana con la curva.
