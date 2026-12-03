# Parche 465: problemas con gráficas y figuras, y al Maquetador

Sigue al 464 (la Calculadora resuelve problemas paso a paso). La calculadora ahora también **dibuja** lo que ayuda a entender el
problema, y el problema resuelto se puede **maquetar** como documento (y de ahí a PDF) con las fórmulas en LaTeX y las figuras.

## Gráficas y figuras

El plan del modelo puede llevar, además de los pasos, dos líneas nuevas (opcionales):

```
GRAFICA: h - g*x^2/2 | 0 | t | altura de la piedra frente al tiempo
FIGURA: polígono | A(0, 0), B(a, 0), C(0, b) | el triángulo rectángulo
FIGURA: círculo | O(0, 0), r | circunferencia de radio r
FIGURA: segmento | P(0, 0), Q(c, 0) | la hipotenusa
```

- Las **gráficas** son funciones de `x` y pueden usar los datos y resultados del problema (`h`, `g`, `t`); el intervalo también
  (`0 | t`). La calculadora las muestrea (241 puntos, los huecos de una asíntota se respetan) **después** de calcular, así que la
  gráfica de la caída acaba justo en el tiempo calculado.
- Las **figuras** son polígonos, circunferencias (centro y radio), segmentos y puntos, con etiqueta. Cada coordenada la calcula la
  calculadora (pueden ser expresiones con los símbolos del problema). Se dibujan **a escala real** (un cuadrado es un cuadrado), con
  el relleno, los lados y los vértices con su nombre.
- Lo que no se puede dibujar (una función sin valores en el intervalo, un punto con un símbolo que no existe) no estropea la
  resolución: simplemente no sale.
- En el cuaderno aparecen en la fase de cálculo, bajo «La calculadora lo dibuja», con su fórmula o su título.

## Maquetar

El botón **Maquetar** (cuando el problema está resuelto) guarda en **Documentos/Problemas**:

- `problema_<primeras palabras>.tex`: un documento LaTeX con título, el enunciado, las siete fases, la tabla de datos, el plan
  numerado, cada paso con su fórmula, la sustitución y el resultado (exacto y aproximado, con unidades), las figuras con su pie,
  las comprobaciones y la respuesta destacada.
- `problema_<...>_figN.png`: cada gráfica y figura en claro, para imprimir.

Y lo abre en el **Maquetador** (dentro del Procesador de textos): paginado en A4 y listo para exportar a **PDF** (o HTML), editar la
fuente o revisarlo con la IA. El documento usa solo lo que entiende el motor LaTeX de SOMA (lo comprueban las pruebas: se maqueta
sin construcciones desconocidas).

En el texto, las unidades salen con superíndices (`m/s²`, `cm²`, `N·m`).

## Archivos

- `src/apps/problema.c/.h`: `GRAFICA` y `FIGURA` en el plan, `pb_figuras` (muestrear y calcular coordenadas), las imágenes en el
  cuaderno y `pb_latex` (el documento).
- `src/apps/calc_problema.inc`: dibujar gráficas y figuras (tema oscuro en la ventana, claro para imprimir), el botón Maquetar, los
  PNG y abrir el Maquetador.

## Pruebas

- `tests/test_problema_465.c`: la gráfica de la caída con `h`, `g` y el intervalo hasta `t` (empieza en 20 y acaba en 0), una con
  asíntota, otra sin valores; un triángulo con los lados calculados, una circunferencia, un segmento hasta la hipotenusa calculada y
  una figura con un símbolo que no existe; el documento LaTeX (tabla, sustitución, figuras, negritas de la respuesta, valor exacto
  junto al aproximado) maquetado por `tex.c` sin errores y con sus tres imágenes.
- `tests/test_calc_problema_464.c`: las dos imágenes en el cuaderno, Maquetar escribe el `.tex` y los dos PNG (que lo son) y lo
  abre; capturas de la ventana y de las figuras.
- En QEMU: el problema desde el orbe, Maquetar y el documento paginado en el Maquetador con sus figuras.

Hace falta `make`.
