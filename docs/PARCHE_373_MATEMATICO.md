# Parche 373: el matemático — un motor matemático exacto para todo el sistema

Un solo motor de cálculo, **exacto y determinista**, que usan la hoja de cálculo, la nueva **Calculadora**, la orden `calc` del shell y
el agente **«el matemático»**. Cuando SOMA trabaja como agente (desde el orbe, el chat o el shell) ya no hace cuentas «de memoria»: un
cálculo directo lo resuelve el motor sin modelo, y en un problema con enunciado el modelo plantea, pide cada operación al motor y
razona con los resultados exactos que recibe.

## El motor (`src/apps/mate*.c`, sin coma flotante de hardware)

- **Números exactos**: enteros de cualquier tamaño (`2^1000`, `500!`), fracciones (`1/3 + 1/6 = 1/2`), los decimales que se escriben
  son fracciones exactas (`0.1 + 0.2 = 3/10`), radicales simplificados (`sqrt(72) = 6*sqrt(2)`, `1/sqrt(2) = sqrt(2)/2`), complejos
  (`sqrt(-4) = 2*i`), constantes `pi`, `e`, `i`, `inf`. Al lado, la aproximación decimal (15 cifras) o, si la fracción es un decimal
  finito, su valor exacto (`1410599/100 = 14105.99`).
- **Funciones**: `sqrt raiz cbrt exp ln log(x) log(x;b) sin cos tan asin acos atan sinh cosh tanh` y sus inversas, `sec csc cot abs
  signo suelo techo redondea trunc factorial mcd mcm mod comb perm fib max min gamma erf hypot`; ángulos notables exactos
  (`sin(pi/6) = 1/2`, `tan(2*pi/3) = -sqrt(3)`, `acos(-1/2) = 2*pi/3`), logaritmos exactos (`log(1/100) = -2`, `log(9, 27) = 2/3`).
- **Álgebra**: `simplifica` (incluye cancelar fracciones de polinomios y sin²+cos²=1), `expande`, `factoriza` (polinomios con raíces
  racionales y enteros: `factoriza(600851475143) = 71 * 839 * 1471 * 6857`), `cociente` de polinomios, `sustituye`.
- **Ecuaciones**: polinomios de cualquier grado (raíces racionales exactas, fórmula de segundo grado con radicales o complejos,
  bicuadradas exactas, el resto con Durand–Kerner), racionales (descartando los polos), con radicales (elevando y comprobando),
  exponenciales, logarítmicas, trigonométricas (avisando de las periódicas), valor absoluto; numéricas si no hay otra (búsqueda en
  [-100, 100]). **Sistemas** lineales exactos (también con parámetros e infinitas soluciones), no lineales por eliminación
  (`x + y = 5, x*y = 6`) o por Newton desde varios puntos.
- **Cálculo**: derivadas (de cualquier orden y parciales), **primitivas** (tabla, cambio de variable, por partes —también la cíclica
  eˣ·sin—, fracciones simples con factores cuadráticos, potencias de seno y coseno, raíces de cuadráticas, `e^(-x^2)` con erf); cada
  primitiva se **comprueba derivándola** antes de darla. **Integrales definidas** exactas (con límites en el infinito) y, si no hay
  primitiva o no es continua, numéricas con Gauss–Kronrod adaptativo; detecta las divergentes. **Límites** (sustitución, L'Hôpital,
  0·∞, ∞−∞ con el conjugado, 1^∞, término dominante en el infinito, laterales, «no existe») comprobados con una estimación numérica
  con extrapolación de Richardson. **Series**: sumas de polinomios en forma cerrada (`sumatorio(k^2, k, 1, n)`), geométricas,
  telescópicas, ζ(2m) exacta, eˣ; numéricas con corrección de cola; avisa si divergen. **Taylor**.
- **Ecuaciones diferenciales** (`edo`): lineales de primer orden (factor integrante), separables (con la solución explícita si se
  puede despejar), lineales de coeficientes constantes de cualquier orden (raíces reales, dobles y complejas) y, en orden 2, la
  particular por variación de parámetros; condiciones iniciales `y(0) = 1, y'(0) = 0`; cada solución se **verifica** en la ecuación.
  Si no hay solución simbólica y se da un punto (`x = 2`), Runge–Kutta 4-5 de paso variable.
- **Matrices**: `[[1,2],[3,4]]`, producto, potencias (`M^-1`, `M^5`), `det`, `inversa`, `traspuesta`, `rango`, `autovalores`
  (polinomio característico exacto con Faddeev–LeVerrier), `identidad`, `prodesc`, `prodvect`, `norma`.
- **Teoría de números**: `esprimo` (Miller–Rabin determinista hasta 3·10²⁴), `factores` (división y Pollard–Brent), `divisores`,
  `sigprimo`, `modpot`, `fraccion` (fracciones continuas).
- **Precisión alta**: `aprox(pi, 50)`, `aprox(sqrt(2), 40)`, `aprox(e^pi - pi, 30)` (π por Machin, raíces enteras, exp y ln en coma
  fija con enteros grandes).
- **Las funciones de la hoja** (`PAGO`, `VNA`, `TIR`, `DESVEST`, `PROMEDIO`…) se pueden usar dentro del motor (las listas se pasan
  como rangos) y `excel("...")` calcula cualquier fórmula de la hoja: las mismas cuentas que en la hoja de cálculo.
- **Sesión**: variables (`a := 3`), funciones (`f(x) := x^2 + 1`), `ans`. Una igualdad con letras se resuelve (`x^2 = 2`); sin letras se
  comprueba (`2+2 = 4` → verdadero).
- Robustez: memoria por cálculo (si se acaba se abandona el cálculo entero), límite de trabajo, la pila nunca pasa de ~26 KiB (los
  hilos del kernel tienen 60), expresiones planas (sumas de miles de términos sin recursión), cerrojo para usarlo desde varios hilos.

## Dónde se usa

- **Hoja de cálculo**: `=MATE("deriva(x^3*sin(x))")`, `=MATE("x^2+1"; A1)` (x, y, z… toman los valores de las celdas).
- **Calculadora** (nueva, icono amarillo con los asistentes): básica, científica y de matemáticas (plantillas con el cursor dentro:
  derivar, integrar, límites, series, resolver, sistemas, matrices, EDO, Taylor, primos, 50 cifras). Historial (flechas o clic para
  reutilizar), variables, grados/radianes, copiar el resultado. El cálculo va en un hilo: la ventana no se para. Orden `calculadora
  [expresión]`.
- **Shell**: `calc <expresión>` (y `mate`), `calc --ayuda`, `calc --vars`, `calc --grados`. Es una herramienta segura del agente.
- **El matemático** (`src/agent/matematico.c`, aparece en Agentes): toda pregunta de matemáticas a SOMA pasa por él.
  - Cálculo directo sin modelo: «¿cuánto es 37 por 48?», «raíz cuadrada de 144», «el 15% de 80», «integral de x^2 entre 0 y 3»,
    «límite de sin(x)/x cuando x tiende a 0», «es primo 97», «mcd de 84 y 36», «resuelve x^2 - 5x + 6 = 0».
  - Problemas con enunciado: el modelo responde en JSON pidiendo `calc` paso a paso y recibe los resultados exactos; la respuesta
    final pasa un **verificador**: toda cifra que no salga del enunciado o de un cálculo del motor (o de un redondeo suyo, o de un
    porcentaje del enunciado) se le devuelve al modelo para que la calcule de verdad. La respuesta lleva la lista de cálculos.
  - El agente general (bucle de herramientas) tiene `calc` y la regla de no calcular nunca de memoria.

## Pruebas

- `tests/test_mate_373.py`: 363 casos frente a **sympy** (exactitud de fracciones, radicales y símbolos; soluciones; primitivas
  comprobadas derivando; límites; series; EDO; matrices; números; precisión alta; errores).
- `tests/fuzz_mate_373.py`: casos aleatorios reproducibles (aritmética racional anidada, enteros de 40 cifras, derivadas de
  composiciones, expansiones, ecuaciones con raíces racionales y cuadráticas con radicales o complejas, determinantes e inversas,
  integrales definidas, fracciones simples, semiprimos y primalidad): miles de casos sin un fallo, también con 32 KiB de pila.
- `tests/test_matematico_373.c`: qué preguntas van al matemático y cuáles no, 22 frases calculadas sin modelo y 22 problemas donde la
  prueba hace de modelo (tren, descuento, interés compuesto, hipoteca con PAGO, rectángulo, Pitágoras, máximo de una función, área,
  carbono 14 con una EDO, probabilidad, caída libre, sistema 3×3, autobuses, tangente, unidades, estadística…), incluido un modelo que
  contesta de memoria o se inventa una cifra (el verificador le obliga a calcular) y uno que escribe mal la expresión.
- `tests/test_mate_hoja_373.c`: `MATE()` en celdas y las funciones de la hoja desde el motor.
- `tests/test_calc_373.c`: la Calculadora pintada de verdad (119 comprobaciones y capturas).
- `tests/prueba_mate_373.py`: en QEMU, `calc` (25 casos), `MATE()` en la hoja, el agente respondiendo sin modelo y la ventana de la
  Calculadora (captura `build/tests/calculadora_373.png`).

La fuente de la interfaz (DejaVu Sans) gana los signos que faltaban (√ ≈ ∫ ∑ ∞ ≤ ≥ ≠ ∂ ⌫, superíndices y subíndices); los glifos
que ya había no cambian.
