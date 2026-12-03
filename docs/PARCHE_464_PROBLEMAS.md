# Parche 464: la Calculadora resuelve problemas paso a paso

La Calculadora tiene un modo nuevo, **Problemas**, pensado para estudiantes: se escribe el enunciado de un problema de
matemáticas o de física tal como lo ponen en clase y SOMA lo resuelve **delante de ti**, como en un libro, en siete fases.

> Se deja caer una piedra desde una altura de 20 m. ¿Cuánto tarda en llegar al suelo y con qué velocidad llega? (g = 9,8 m/s²)

## La regla: la IA dirige, la calculadora calcula

El modelo de lenguaje **no hace ninguna cuenta**. Solo dirige la resolución; cada operación la hace la calculadora exacta de SOMA
(el mismo motor que la hoja de cálculo y la orden `calc`), que trabaja con fracciones, radicales y π sin redondear.

| Fase | Quién | Qué |
|---|---|---|
| 1. Planteamiento | IA | tipo de problema, qué se pide y qué idea o ley se usa |
| 2. Datos | IA | los datos del enunciado (y las constantes) con símbolo, valor y unidad |
| 3. Plan | IA | los pasos como **fórmulas**, sin resultados: `t = sqrt(2*h/g)` |
| 4. Cómo se comprobará | IA | igualdades que deben cumplirse: `g*t^2/2 = h` |
| — revisión | SOMA | símbolos que existen, fórmulas que se leen, ninguna cifra inventada |
| 5. Cálculo | calculadora | los datos y cada paso, uno a uno: fórmula, sustitución y resultado exacto y decimal |
| 6. Comprobación | calculadora | cada igualdad con los resultados |
| 7. Respuesta | IA + SOMA | la IA redacta sin cifras (`{t}`) y SOMA pone los valores calculados |

**Revisión del plan.** Antes de calcular nada, SOMA comprueba que cada paso usa solo datos o pasos anteriores, que la calculadora
entiende la fórmula y que **no hay cifras que no salgan del enunciado** (salvo números pequeños como 2 o 1/2 y factores de
unidades como 1000 o 3600). Si el modelo escribe un resultado «de memoria» (`v = 19.8`), se le devuelve con el fallo exacto («el
PASO 2 lleva la cifra 19.8, que no está en el enunciado: si es un resultado, no lo escribas (pon la fórmula)»). Lo mismo si la
calculadora no puede con un paso. Como mucho dos rondas de corrección.

**Ecuaciones y sistemas.** `resuelve(x*(x + 1) = A, x)` da todas las soluciones (`x = -3, x = 2`) y se elige la que tiene sentido:
la que diga el plan («la positiva», «la mayor») o, si solo hay una positiva, esa. Un paso `x, y | resuelve([x + y = S, x - y = D],
[x, y])` reparte la solución del sistema.

**Respuesta.** La IA escribe la respuesta definitiva con `{t}` y `{v}` en lugar de cifras; SOMA los cambia por los valores
calculados con su unidad (**≈ 2,02 s**). Si aun así escribe una cifra que no ha calculado la calculadora, se le pide otra vez y,
si no, la respuesta es la lista de resultados.

## En la ventana

- Arriba, el enunciado (Intro resuelve; Mayús+Intro, nueva línea), **Resolver** / **Detener**, **Ejemplo** (ocho problemas: caída
  libre, movimiento acelerado, ecuación de segundo grado, sistema, ley de Ohm, área entre curvas, interés compuesto, tiro
  parabólico) y **Copiar** (el cuaderno en Markdown con LaTeX).
- Las siete fases como una línea de tiempo: la que está en marcha late y una luz recorre la unión hasta ella; las hechas, en
  amarillo con su marca; un fallo, en rojo.
- El cuaderno, maquetado con el motor de Markdown y LaTeX del chat: la tabla de datos, el plan con sus fórmulas, cada paso como
  $$t = \sqrt{\frac{2h}{g}} = \sqrt{\frac{2 \cdot 20}{9{,}8}} = \frac{10\sqrt{2}}{7} \approx 2{,}02\ \mathrm{s}$$
  las comprobaciones con ✓ y la respuesta destacada. Se va escribiendo mientras avanza: **el plan se ve llegar mientras la IA lo
  escribe** (streaming) y entre paso y paso de la calculadora hay una pausa breve para seguirlo. La rueda sube; abajo del todo,
  vuelve a seguir lo último.
- Abajo, lo que se está haciendo en ese momento («La calculadora exacta hace el paso 2 de 3…», segundos, y lo último que razona la
  IA si es un modelo que piensa).

## Desde el orbe

El matemático manda aquí los problemas con enunciado (los cálculos directos siguen sin modelo). Ahora también reconoce los de
física con un solo dato («se deja caer una piedra desde 20 m: ¿cuánto tarda?», «se lanza un proyectil a 30 m/s, qué altura
máxima alcanza») y «resuelve este problema: …». Con el escritorio, la Calculadora se abre en Problemas y se ve resolverlo; el orbe
contesta con la respuesta, los pasos con sus fórmulas y cuántas comprobaciones se cumplen.

## Fórmulas en LaTeX (`mate_tex.c`)

Un lector propio de la sintaxis de la calculadora que la escribe en LaTeX sin simplificar nada: fracciones, raíces (también
`x^(1/2)`), potencias, valor absoluto, logaritmos con base, trigonométricas (`\sin x`), letras griegas por su nombre, subíndices
(`v0` → $v_0$, `v_max` → $v_{\mathrm{max}}$), coma decimal y miles con espacio fino, notación científica, derivadas, integrales
(con límites), límites, sumatorios, combinatorios, listas y matrices. Con sustitución: cada símbolo por su valor y los paréntesis que
hagan falta.

## Archivos

- `src/apps/problema.c/.h`: el resolutor (leer el plan, revisarlo, calcular, comprobar, la respuesta, el cuaderno) y el hilo.
- `src/apps/mate_tex.c/.h`: de la calculadora a LaTeX.
- `src/apps/calc_problema.inc` y `calc_app.c`: el modo Problemas.
- `src/agent/matematico.c`: los problemas con enunciado van al resolutor; la detección de los de física.
- `src/ui/gui_abrir.c`: `gui_open_problema`.

## Pruebas

- `tests/test_problema_464.c` (68 comprobaciones con ASan): 24 fórmulas en LaTeX, leer planes con las manías de los modelos
  (viñetas, negritas, «PASO 1:», √, ·, coma decimal, unidades pegadas al valor), la revisión (cifra colada, símbolo que no existe,
  nombre reservado, incógnita de `resuelve` ya usada), siete problemas completos (caída libre, cambio de unidades, segundo grado,
  sistema, mínimo con derivadas, ley de Ohm con la `I` de intensidad), el modelo que cuela un resultado o escribe una función que
  no existe (se corrige; a la tercera, falla), la respuesta con cifras inventadas, una comprobación que no se cumple, sin modelo,
  «no es un problema», el plan a medio llegar y 3000 planes mutados.
- `tests/test_calc_problema_464.c`: la ventana pintada con fuentes y fórmulas reales (el plan llegando, calculando, resuelto,
  fallo, ventana estrecha), la rueda, copiar, Esc.
- `tests/test_matematico_373.c`: cinco frases más para la detección.

Hace falta `make`.
