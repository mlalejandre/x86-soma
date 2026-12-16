# Parche 845: los números de JavaScript van por el procesador (SSE2) en el navegador

Tercer parche de la serie de velocidad del navegador. Marca: `SOMA_845_F64_HW`.

## Qué pasaba

El motor de JavaScript representa los números como dobles IEEE-754 y los opera **por software** (`src/apps/web_f64.c`): el núcleo
se compila sin FPU (`-mgeneral-regs-only`) y el motor nació dentro del núcleo. Desde el 202 el navegador corre como proceso de
ring 3 (`websvc`), y los procesos sí tienen la FPU: el núcleo guarda su estado SSE/AVX en cada cambio de hilo (021, 241) y Python
ya la usa. Aun así el navegador seguía sumando, multiplicando y dividiendo decimales con decenas de instrucciones de enteros.

## Qué cambia

- En `websvc`, `web_f64.c` se compila aparte con SSE2 (`-msse2 -mfpmath=sse -DSOMA_F64_HW=1`, sin `-mgeneral-regs-only`). El
  resto del navegador, el núcleo y los demás programas no cambian.
- Con `SOMA_F64_HW`, suma, resta, producto, cociente, raíz cuadrada, comparaciones y conversión de enteros son una instrucción
  del procesador. Todo lo demás (exp, log, pow, trigonometría, `%`, redondeos, conversión a y desde texto) sigue igual, pero se
  apoya en esas operaciones y por eso también va más rápido.
- SSE2 redondea al más cercano par, igual que el código de software, así que **los bits son los mismos**. Lo único que el
  procesador haría distinto son los bits internos de un NaN: se devuelve siempre el NaN canónico, como hacía el software.
- Nueva orden `navegador velocidad`: abre en el navegador de verdad una página con tareas típicas (bucles de enteros y decimales,
  trigonometría, objetos, cadenas, JSON, regex y ordenar), mide cada una y comprueba su resultado con el de V8 (si uno no coincide
  dice MAL). Sirve para comparar parches en QEMU y en un equipo real.

## Medidas

En el anfitrión, un bucle de producto y suma (20 millones) pasa de 332 ms a 81 ms (×4,1), y la propia operación pasa de unas 60–100
instrucciones a una.

En **QEMU sin KVM** la ganancia no se ve: QEMU emula cada instrucción SSE con su propio software de coma flotante, así que una suma
SSE cuesta allí lo mismo que la nuestra. Cuatro pasadas de `navegador velocidad` dieron entre 3,5 y 5,5 s con y sin el parche (el
ruido de QEMU es mayor que la diferencia). En un equipo real (o con KVM) las operaciones SSE son nativas: ahí es donde se nota, en
páginas con mucha cuenta (gráficos, lienzo, mapas, WebAssembly con `f64`).

## Por qué no cambia nada

- `tests/test_f64_hw_845.c` (en `make test`) compila `web_f64.c` dos veces, con y sin SSE2, y compara los bits de las dos en
  17 millones de casos: todos los pares de una lista de valores especiales (ceros con signo, subnormales, el mayor finito,
  infinitos, NaN, enteros grandes, 0,1...), millones de pares al azar (bits cualquiera, enteros, fracciones, vecinos que se restan
  con cancelación, resultados subnormales y desbordamientos) y las funciones compuestas y la conversión a texto. Todos iguales.
- `navegador velocidad` comprueba en QEMU que los resultados de las ocho tareas son los de V8 con el parche.
- Requisito: MXCSR en su estado inicial (redondeo al más cercano, sin FTZ/DAZ), que es como el núcleo arranca cada proceso.
