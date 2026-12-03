# Parche 466: análisis dimensional en los problemas

El resolutor de problemas (464, 465) comprueba ahora las **unidades** de cada paso, sin IA y de forma determinista: es lo que un
profesor de física mira primero, y caza los errores típicos del modelo antes de calcular.

## Qué comprueba

- **Que cada fórmula da la unidad que dice el paso.** Con las unidades de los datos, `sqrt(2*h/g)` da `s`; `h/t^2` da `m/s^2`, y si
  el paso dice `m/s` se le devuelve al modelo: «el PASO 2 (v): con las unidades de los datos la fórmula da m/s^2, pero el paso dice
  m/s».
- **Que no falta (ni sobra) un cambio de unidades.** Si la velocidad está en km/h y la distancia se pide en metros, `vkmh*t`
  tiene la dimensión correcta pero el factor no: «un dato está en otras unidades que las del paso (m): falta el cambio de
  unidades». `vkmh*1000/3600` está bien.
- **Sumas y restas** de cosas distintas (metros más segundos) o de lo mismo en unidades distintas (km más m sin convertir).
- **Funciones**: senos, cosenos, logaritmos y exponenciales solo de algo sin unidades; un **ángulo en grados** dentro de `sin`
  sin multiplicarlo por `pi/180` (la calculadora trabaja en radianes).
- Raíces y potencias (`sqrt(m^2) = m`), `max`/`min` de cosas comparables, factoriales sin unidades.
- **Las comprobaciones**: los dos lados de cada igualdad con la misma unidad.

Lo que no se puede saber (un dato sin unidad, `resuelve`, una función del usuario, un número suelto sumado) no se juzga: no hay
falsas alarmas por eso. Los problemas de matemáticas sin unidades no cambian.

## Qué pasa si no cuadra

Se le devuelve al modelo **una vez** con los fallos exactos, junto con los de la revisión del plan. Si después sigue sin cuadrar,
el problema se calcula igualmente y el cuaderno lo avisa en el paso («Unidades: × falta pasar a las unidades del paso (m)») y en
la comprobación; la respuesta lleva el aviso. Si cuadra, cada paso lleva «Unidades: ✓ m/s» y la comprobación añade «Análisis
dimensional (lo hace SOMA, sin IA): las unidades cuadran en N sitios — se cumple». También va en el documento del Maquetador.

## Las unidades que entiende

Las del SI y sus derivadas (m, kg, s, A, K, mol, cd, N, J, W, Pa, Hz, C, V, Ω u ohm, F, T, Wb, H), con prefijos (G, M, k, h, d, c,
m, µ o u, n, p), y g, t, L, min, h, día, semana, año, km/h, kWh, Wh, eV, cal, CV, bar, atm, mmHg, rad, grados (º, °), rpm,
vueltas, ºC, %, € (y $), también en palabras (metros, segundos, horas, newtons, julios, ohmios...). Se escriben como lo hacen los
modelos: `m/s^2`, `m/s2`, `kg·m/s²`, `s⁻¹`, `N m`, `J/(kg*K)`.

## Archivos

- `src/apps/magnitudes.c/.h`: leer unidades, la unidad de una expresión, los factores de cambio.
- `src/apps/problema.c/.h`: `pb_unidades` y su uso en `pb_resuelve`, el cuaderno y el documento LaTeX; la regla 6 del plan.

## Pruebas

`tests/test_unidades_466.c` (81 comprobaciones): 32 unidades y 5 que no lo son, 33 fórmulas (bien, mal y desconocidas), el
resolutor con una fórmula de dimensión equivocada (se corrige), un cambio de unidades que falta (se corrige y da 6000 m), uno que
sigue mal tras decírselo (se calcula y se avisa), un ángulo en grados dentro del seno (se corrige) y un problema sin unidades.
También compila con clang -Werror.

Hace falta `make`.
