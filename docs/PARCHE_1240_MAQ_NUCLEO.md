# Parche 1240: SOMA PC y SOMA MAC, en un núcleo para ellos solos

<!-- SOMA_1240_MAQ_NUCLEO -->

Va encima del 1239. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Octavo de la serie de estabilidad.

El navegador, el vídeo y la IA corren desde el [871](PARCHE_871_NUCLEO_PROPIO.md) en un núcleo del procesador para ellos solos. SOMA PC y SOMA MAC seguían en el mismo que pinta el escritorio y atiende el teclado: un Pentium MMX a toda velocidad se lo repartía con todo lo demás.

## Qué cambia

- La máquina que se enciende pide un núcleo propio. En el T480s, el escritorio y el emulador dejan de turnarse.
- Solo si sobran, con la regla de siempre: cuatro núcleos o más en marcha y dos libres aparte. Si no, todo sigue como antes. Al apagar, el núcleo se devuelve.
- La consola lo dice («somapc: nucleo propio 2») y `cpus` lo cuenta. Con la opción de arranque `soma.nucleo_propio=no` se apaga para todos.

Es una opción más al lanzar un proceso aislado (`SBX_L_NUCLEO`). El mecanismo es el del 871, sin cambios, y ya sabía esperar avisos.

## Pruebas

En QEMU con cuatro núcleos (`NUCLEOS=4`), además de con dos: `prueba_hilos_1229` (quince encendidos, con su núcleo dado y devuelto), DOS, disco, CD, Voodoo y los dos Mac.

**Lo que no se puede medir aquí es la ganancia**: el ordenador de desarrollo tiene dos núcleos y QEMU finge cuatro. Por eso mismo, la prueba de sonido corta a veces una nota con cuatro núcleos fingidos, igual en esta versión que en la anterior (una de cada cuatro). En el T480s hay que escucharlo.

## Archivos protegidos

Toca `src/arch/x86_64/sandbox.c` y `sandbox.h`, con permiso del autor (27/12/2026).
