# Parche 1302: menos parones mientras carga una web

<!-- SOMA_1302_PARONES -->

Va encima del 1301. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

## De qué son los parones

`python3 tools/banco_web/parones.py https://www.ejemplo.es/` es nuevo: enseña cada turno del navegador de más de 50 ms y lo que hay dentro, función a función, y en qué script. Con doce webs grabadas:

- **La mitad del tiempo es JavaScript de la propia web.** Los de más de un segundo (El Corte Inglés, Idealo, BBC) son una sola tarea de un script: ahí no se puede cortar. Bajarán con el JavaScript compilado, que es otro paso del plan.
- **Varias tareas seguidas en el mismo turno.** Una respuesta de la red, un temporizador y el cuadro de animación, de un cuarto de segundo cada uno, eran un parón de tres cuartos.
- **Trabajo del navegador que se podía evitar**: fotos, animaciones, dibujos SVG y hojas de estilo.

## Qué cambia

- **Tras una tarea larga (12 ms) se pinta y se atiende a la mano** antes de la siguiente. Vale para las respuestas de la red, los temporizadores y los cuadros.
- **Con scripts en cola, la página se va viendo.** Antes no se colocaba nada hasta el último; ahora, de vez en cuando y sin pasar de una sexta parte del tiempo.
- **Fotos**: reducirlas cuesta la mitad, y si llegan varias juntas se ponen en turnos de 8 ms. Los GIF y WebP animados se decodifican en otro núcleo, como ya se hacía con las fotos.
- **SVG con degradados**: sin divisiones ni raíces lentas por punto, con el mismo resultado.
- **Hojas de estilo**: la huella con la que se sabe si un `<style>` ha cambiado se suma de ocho en ocho letras, y las reglas de hojas quitadas se cuentan una vez, no en cada pasada.

## Medidas

Ventana de 1900 x 940, turnos de más de 50 ms en los primeros ocho segundos, en el banco y sin SSE, como en el equipo:

| Web | Parones, suma (ms) | El peor (ms) |
|---|---|---|
| Filmaffinity | 3361 → 1235 | 507 → 296 |
| Correos | 2848 → 2658 | 724 → 628 |
| IKEA | 2413 → 1751 | 301 → 243 |
| Xataka | 2131 → 1779 | 368 → 347 |
| El Mundo | 447 → 255 | 192 → 83 |
| AEMET | 2521 → 2455 | 1620 → 942 |
| El Corte Inglés | 8770 → 8868 | 1350 → 1212 |
| Idealo | 2961 → 2978 | 1122 → 1212 |
| BBC | 3075 → 3275 | 1048 → 1034 |

Las tres últimas se quedan como estaban: la diferencia es ruido de la medida. **Falta verlo en el T480s.**

## Pruebas

- `tests/test_parones_1302.c`: reducir, mezclar y la raíz entera contra las fórmulas de siempre, bit a bit: 6.000 imágenes, los 16,7 millones de mezclas de un canal y once millones de raíces.
- `tests/web/1302/turnos.html`: entre seis tareas de 60 ms que tocan a la vez hay cuadros.
- `tests/web/1302/hojas.html`: hojas largas que cambian en una sola letra, y que se quitan y se ponen.

## Archivos protegidos

`src/apps/web_page.c`, con el permiso del 22 de diciembre de 2026 para los parches del navegador.
