# Parche 1623: programas propios en los núcleos de la gráfica

<!-- SOMA_1623_INTEL_CALCULO -->

Va encima del 1622. Segundo paso de la fase G de [GRAFICA_PLAN.md](GRAFICA_PLAN.md).

## Qué es

El [1620](PARCHE_1620_INTEL_MOTOR.md) preguntó si los motores cumplen una orden, y en el T480s la cumplen los dos. Ahora el motor 3D ejecuta **programas** de SOMA en sus 24 núcleos, por el camino de cálculo: se le dice dónde está el programa, qué memorias ve y cuántas veces ejecutarlo. Es más corto que el de los triángulos y sirve para todo lo que sea hacer una imagen punto a punto.

Los dos primeros programas son los modos de imagen de Consolas: uno para CRT y otro para Nítida, Líneas y LCD. Usan las mismas cuentas enteras que el procesador, así que tiene que salir **la misma imagen, punto a punto**. Eso permite comprobarlos solos.

## Cómo se prueba

`pantalla motor` hace tres imágenes con la gráfica y las compara con las del procesador. Dice si son iguales, cuánto ha tardado cada uno y a qué velocidad iba la gráfica. No toca la pantalla. `escritorio banco intel` lo hace también, al final y con el informe ya guardado.

Si no contesta, se reinicia el motor y se apuntan sus registros. El programa solo alcanza las memorias que se le dan: una dirección mala no llega a nada de SOMA.

## De dónde salen los programas

Se escriben en GLSL en `src/arch/x86_64/eu` y se traducen una vez, en el PC, con `tools/eu_compila.py`, que usa el compilador de Mesa y su gráfica simulada. En el repositorio está el resultado (`pc_intel_programas.h`, 3 KB). Para compilar SOMA no hace falta Mesa, y SOMA no lleva dentro ningún traductor.

## Pruebas

`tests/test_intel_calculo_1623.c`, en tres pasos:

1. Las cuentas dan lo mismo que `src/apps/emu_filtro.c` en los cuatro modos y nueve tamaños.
2. Cada programa se ejecuta, instrucción a instrucción, en un intérprete de los núcleos de la gráfica (`tests/eu_simulada.h`).
3. Una gráfica simulada sigue las órdenes, comprueba cada campo, lanza los hilos en ese intérprete y mira que no se escriba fuera.

Lo que no puede decir una prueba en el PC es si el equipo de verdad hace lo que dice el manual. Eso lo dice el T480s.
