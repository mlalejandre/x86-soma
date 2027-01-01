# Parche 1635: las mezclas del escritorio, de ocho en ocho puntos

<!-- SOMA_1635_DIBUJO_SIMD -->

Va encima del 1634. Abre la tanda de procesador.

El núcleo se compila sin instrucciones de vectores (SIMD), así que las ventanas translúcidas, las sombras, los velos y el texto suavizado se mezclaban punto a punto. Según [GRAFICA_T480S.md](GRAFICA_T480S.md), recomponer la pantalla del portátil cuesta unos 4 ms con ventanas opacas y de 10 a 11 con translúcidas: la diferencia es esa cuenta.

Ahora van de 8 en 8 puntos con AVX2 (el T480s lo tiene) o de 4 en 4 con SSE2 (cualquier x86_64). Las cuentas son las mismas, sin un bit de diferencia. El navegador usa lo mismo para pintar sus páginas.

| Mezcla | SSE2 | AVX2 |
|---|---|---|
| Ventana translúcida | 2,9 veces más rápida | 4,8 |
| Fundidos de las animaciones | 3,2 | 7,3 |
| Velo sobre una foto | 9,4 | 16 |
| Imágenes con transparencia | 5,0 | 8,4 |
| Texto y máscaras | 4,3 | 6,8 |
| Sombras | 4,1 | 2,4 |
| Cajas redondeadas | 3,4 | 5,4 |

Medido en un servidor, con la memoria ya en la caché y solo la función de mezcla. En el portátil ganará menos, porque también cuenta la memoria: lo dirá `escritorio banco`.

## Por qué se puede en el núcleo

Los registros de vectores solo los guarda quien tiene algo en ellos: los procesos, al cambiar de hilo.

- Un hilo del núcleo que no es de ningún proceso los encuentra libres, y nadie le quita el procesador a medias.
- Las interrupciones se siguen compilando sin SIMD y no dibujan.
- Dentro de una llamada al sistema los registros son del proceso. Ahí se usan los bucles de siempre (`usermode_cur`).
- Un núcleo secundario los pone a cero antes de ejecutar un programa (875).

Solo un archivo del núcleo se compila con SIMD: `src/arch/x86_64/fb_simd.c`.

## Para el autor

- `cpus` dice qué se está usando: `mezclas del escritorio: AVX2`.
- `soma.simd=off` en GRUB vuelve a los bucles de siempre, por si hay que comparar.
- `tools/pixeles_iguales.py` admite `--cpu max` y `--antes 'escritorio opacidad 60'`, para comparar también ventanas translúcidas.
- aarch64 no cambia.

## Pruebas

- `tests/test_fb_simd_1635.c`: con el `fb.c` de verdad, cada función contra su bucle. Todos los alfas con todos los colores y fondos, todos los anchos de 1 a 40 desde distintas columnas, y que no se toque nada de fuera. Con `banco` da los tiempos.
- `tools/pixeles_iguales.py`: las 34 pantallas contra el 1627, y siete con las ventanas al 60 % contra el 1634, con SSE2 y con AVX2.
