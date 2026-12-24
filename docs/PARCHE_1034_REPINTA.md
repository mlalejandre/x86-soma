# Parche 1034: pasar el ratón o cambiar un color ya no recoloca la página entera

<!-- SOMA_1034_REPINTA -->

## Qué pasaba

Desde el 994 los estilos se recalculan solo donde hace falta, pero después se colocaba otra vez la página entera. Pasar el ratón por un menú cambia de color un enlace y ya está: no se mueve nada, y aun así una página larga gastaba entre 20 y 300 ms.

## Cómo va

Al recalcular un elemento se compara su estilo con el que tenía. Hay tres resultados:

| Nivel | Qué ha cambiado | Qué se hace |
|---|---|---|
| Nada | Ha salido lo mismo | Nada |
| Se ve | Color, fondo, sombra, borde redondeado, opacidad, filtro, transformación, visibilidad… | Se pinta |
| Mueve | Cualquier otra cosa | Se coloca y se pinta |

La lista es la de lo que solo se ve; todo lo demás cuenta como que mueve. El atajo solo vale si desde la última vez no ha entrado ni salido nada, no ha llegado una fuente ni una foto y solo han cambiado atributos de estilo (`class`, `style`, `data-*`, `aria-*`).

Una transformación no mueve a los demás, pero puede alargar la página, así que en ese caso se vuelve a medir hasta dónde llega.

## Medidas

En el banco, con el ratón paseando por la página a 1900x960. Milisegundos de procesador por movimiento, media y peor, dos pasadas:

| Web | Antes | Ahora |
|---|---|---|
| rtve.es | 11,0 / 211 · 11,0 / 205 | 2,6 / 32 · 2,6 / 22 |
| elmundo.es | 4,8 / 65 · 3,6 / 35 | 3,2 / 29 · 3,1 / 21 |
| wikipedia.org | 9,3 / 45 · 8,8 / 44 | 7,0 / 27 · 6,0 / 30 |
| marca.com | 7,0 / 86 · 7,6 / 117 | 13,0 / 81 · 12,7 / 72 |
| github.com | 3,1 / 28 · 2,6 / 28 | 7,5 / 36 · 5,4 / 26 |
| elcorteingles.es | 10,0 / 306 · 1,7 / 76 | 2,7 / 92 · 2,8 / 95 |

En marca.com y github.com la media sube. No es que cada cambio cueste más: antes, tras colocar la página se esperaba un poco antes de atender el siguiente, y varios se juntaban o quedaban fuera de la medida. Ahora se atienden todos, así que el color cambia antes.

## Comprobado

- Con `BANCO_REPINTA=1`, cada vez que se toma el atajo se hace también el camino largo y se comparan todas las cajas, el tamaño del documento y tres pantallas punto por punto. En las diez webs grabadas, más de 1.400 veces y ninguna distinta.
- `tests/web/1034_repinta.html` pone y quita al azar 25 clases, unas que se ven y otras que mueven, en 40 bloques con flex, rejilla, listas con contadores, dibujos y texto suelto. Ochenta semillas sin diferencias; cuatro quedan en `test_motor_web_959.py`. Así salieron cinco casos que se escapaban.
- Un sexto salió después, con la portada de la BBC: un texto cambiado con `nodeValue` o `data` (es lo que usa React) no avisaba a nadie. Ahora avisa, y la prueba lo mira.
- ASan y UBSan, limpios.

## El mapa de memoria de aarch64

Al pasar la comprobación completa, la imagen de QEMU virt para aarch64 ya no cabía con gcc 15, que es el que usa GitHub: llegaba al montón, y el enlazador lo para. Con gcc 13 quedaban 44 KiB. El montón, las pilas y la reserva de marcos suben 16 MiB (`src/arch/aarch64/platform.h` y `linker_aarch64.ld`). La Raspberry Pi 5 y x86_64 no cambian.

## Límites

- Si algo se mueve, se sigue colocando la página entera. Colocar solo lo que cambia es lo siguiente de la lista de `NAVEGADOR_SIGUE.md`.
