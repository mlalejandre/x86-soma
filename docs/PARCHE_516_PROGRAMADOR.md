# Parche 516 — El Programador arregla solo la estructura del código

<!-- SOMA_516_PROGRAMADOR -->

## El problema

Los modelos que usa el Programador son pequeños y fallan en lo más simple: olvidan la `}` que cierra un `while`, ponen una de
más, se comen la `{` de una cabecera, dejan un `(` o una comilla sin cerrar. Hasta ahora eso costaba una llamada de reparación
al modelo (lenta) y el encargo solo decía «Se esperaba '}'» en la última línea, que no es donde está el fallo; el modelo,
igual de pequeño, solía devolver el mismo error.

## Qué cambia

**Nuevo `src/apps/coder_estructura.c`** (sin dependencias; el mismo código en el núcleo y en las pruebas del anfitrión), para los
lenguajes de llaves (SOMA-LANG, C y JavaScript; Python y HTML no se tocan):

- **Reparación sin llamar al modelo.** Solo actúa si el recuento dice que falta o sobra algo; un programa equilibrado no se toca
  (tampoco las llaves de cadenas y comentarios).
  - Bloque `{` sin cerrar: se cierra donde la **sangría** dice que acabó (la primera línea con la misma sangría o menos que la
    cabecera), antes de las líneas en blanco; delante de un `else` se pone `} else`. Si hace falta, varios a la vez (anidados).
  - `}` de más: se quita la que no está donde su sangría dice (`{ ... } }`, o una suelta sin bloque abierto).
  - Falta la `{` de una cabecera (`while (x)`, `} else`, `fn`, `function`, una función de C) y la línea siguiente va más
    adentro: se repone.
  - `if (x > 0 {` y `f(a, b;`: se cierra el `(` (no toca los `;` de un `for`).
  - Comilla sin cerrar: `print("Fizz);` → `print("Fizz");` (se cierra delante del primer `)` que va seguido de `;` `)` `}` `,`
    o del final). Las plantillas `` `...` `` de JavaScript de varias líneas no se tocan.
  - Lo que sigue abierto **al final del archivo no se inventa**: eso es una respuesta cortada y la rehace el modelo, como antes.
- **El arreglo solo se queda si verifica mejor** (compila, pasa las comprobaciones y las pruebas): se mide con el mismo
  `verify()` que todo lo demás. El registro del trabajo dice «Estructura: N arreglos de llaves, paréntesis o comillas sin gastar
  llamadas».
- **Cuando sí hay que pedírselo al modelo**, el encargo de reparación lleva una línea nueva con el sitio exacto y su contexto
  numerado: «ESTRUCTURA: El '{' abierto en la línea 2 no se cierra nunca: falta su '}'. Revisa que cada bloque termine donde
  acaba su sangría.», «En la línea 7 hay un ')' pero lo abierto es un '[' de la línea 6», «Sobra un '}' en la línea 9»...
- El encargo de generar pide además sangrar 4 espacios por bloque y cerrar cada `{` en su línea con la misma sangría: eso hace
  que la reparación por sangría acierte casi siempre.

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_coder_estructura_516` (nueva): casos sueltos de SOMA-LANG, C y JS, lo que NO se toca y el diagnóstico | 325 comprobaciones, 0 fallos |
| Estrés en los 6 programas de `workspace/*.soma` + uno de C y uno de JS: se borra cada `}` que empieza línea, se añade una `}` de más tras cada `;` y se quita cada `{` de final de línea, uno a uno | 259/259 devueltos exactamente al original (se exige ≥ 90 %) |
| `test_coder_sim`: 7 escenarios nuevos de modelo torpe (llave olvidada, `}` antes de `else`, llave de más, paréntesis, comilla, JS, cortada) | 23/23 escenarios; los 5 de estructura se resuelven sin llamada de reparación |
| `test_coder_235`, `test_coder_py_239`, `test_coder_c_265`, `test_coder_js_275`, `test_coder_run_333`, `test_coder_visual_365`, `test_lang`, `test_lang_264` | sin fallos |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; `make pruebas-lang` (SOMA-LANG y el Programador): todo bien; otras pruebas del anfitrión (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades): 21 bien, ninguna falla |

No se ha probado con un modelo real en QEMU (allí no hay modelo de lenguaje): las pruebas usan un modelo simulado que comete
esos errores a propósito.

## Para probarlo

En el Programador, pide algo con bucles y condiciones a un modelo pequeño; si sale con llaves mal, el registro mostrará la línea
«Estructura: ...» y el programa se guardará sin una vuelta más.
