# Parche 939: GitHub pasa las pruebas en paralelo y dice qué ha fallado

<!-- SOMA_939_CI_RAPIDA -->

Segundo punto de la lista de mejoras urgentes («un ritmo que se pueda verificar»). Las pruebas del anfitrión de GitHub (`make ci`)
tardaban unas **2 horas** por ejecución y, si fallaban, el resumen público solo decía «Process completed with exit code 2». Para
saber qué prueba había fallado hacía falta entrar con la cuenta del autor y leer el registro: así estuvieron en rojo del 863 al 926
sin que se viera (937).

## Qué cambia

- **`make ci-rapido`**: las mismas órdenes que `make test STRICT=1` (el mismo conjunto que `make ci`, ninguna de menos: lo comprueba
  la prueba) y la auditoría estricta, pero en paralelo con `tools/pruebas_rapidas.py` (374), un hilo por núcleo y con la caché de
  compilación (919, 936). Lo que falla en paralelo se repite solo, para separar un choque entre pruebas de un fallo de verdad.
- **GitHub lo usa** en el trabajo de las pruebas del anfitrión (Ubuntu y Mac) y en el aviso del compilador nuevo.
- **De cada fallo de verdad**, `pruebas_rapidas` imprime el final de su registro y, en GitHub Actions, una **anotación**
  `::error title=prueba X::<su primera línea de error>`. Las anotaciones salen en el resumen de la ejecución, que se ve sin iniciar
  sesión: el rojo dice qué prueba y por qué.
- Si la herramienta no puede ir (no lee la receta, una excepción suya), sale con **3** y `make ci-rapido` repite en serie con
  `make ci`: un fallo de la herramienta nunca da por buena ni por mala una prueba.
- `make ci` sigue igual (en serie), y `github_check --completo` lo sigue pasando.

## Cuánto

| Dónde | `make ci` (en serie) | `make ci-rapido` |
|---|---|---|
| Esta máquina de trabajo (2 núcleos) | unas 2 h 30 min | **36 min 40 s** (538 grupos, 0 fallos, ninguno repetido) |
| GitHub, Ubuntu 24.04 (4 núcleos) | 1 h 58 min (ejecución 134) | se verá en la próxima |

## Pruebas

- `test_ci_rapida_939` (en `make test`): ci.yml usa `make ci-rapido` en los dos trabajos; la regla del Makefile lleva STRICT=1, la
  auditoría y la vuelta a `make ci`; la receta de `pruebas_rapidas` tiene las mismas pruebas que `make -n test STRICT=1`, y con
  `-Werror`; la primera línea mala de un registro es la del fallo y no la orden del compilador; una excepción de la herramienta sale
  con 3; y, de punta a punta con un Makefile de mentira, una prueba que falla da salida 1, el final de su registro y la anotación.
- `test_github_ci_645` sigue pasando (máquinas fijas, nombres con comillas).
