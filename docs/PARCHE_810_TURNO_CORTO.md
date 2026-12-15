# Parche 810: el agente no retiene la pantalla más de lo necesario

Marcador: `SOMA_810_TURNO_CORTO`. Sale de buscar, leyendo el código, qué puede tener el escritorio parado varios segundos (en el
ThinkPad se midieron vueltas de 9 y 11 s). Mientras un hilo tiene el turno de pantalla, el escritorio espera (809).

## Dos sitios que lo retenían de más

1. **Escribir un archivo «en vivo».** Cuando el agente escribe un archivo de texto, el Bloc de notas lo enseña tecleándose. Eso
   ocurre con el turno cogido, y cada paso es una recomposición entera, un volcado y 20 ms. Los trozos eran de `4 + tamaño/80`
   letras, pero con un tope de 200, así que un archivo grande daba muchos pasos:

   | archivo | pasos antes | ahora |
   |---:|---:|---:|
   | 16 KB | 80 | 40 |
   | 100 KB | 500 | 40 |
   | 1 MB | 5.243 | 40 |

   Con unos 7 ms por recomposición en el ThinkPad, 100 KB eran unos 13 s con el escritorio parado: encaja con lo medido. Ahora son
   como mucho 40 pasos, alrededor de un segundo, sea cual sea el tamaño; los trozos crecen con el archivo. Aquí el turno no se
   suelta entre pasos: el Bloc de notas escribe en la instancia que tenga el foco, y si el usuario cambiara de ventana a mitad, el
   agente seguiría escribiendo en otra.

2. **Abrir una página en el navegador.** El agente esperaba con el turno cogido a que el navegador acabara de cargar: hasta 3 s,
   y después hasta 0,3 s más. Ahora, mientras espera, devuelve el turno y el escritorio sigue vivo (`gui_turno_respira`, en
   `gui_agente.c`); luego lo vuelve a pedir. Solo lo hace si el turno es del agente y no está anidado; si no, espera como antes.

## Pruebas

- `tests/test_turno_corto_810.py`: el cálculo de pasos para tamaños de 10 letras a 1 MB (como mucho 40; antes 500 con 100 KB),
  que la espera devuelve y vuelve a pedir el turno solo cuando es del agente, y que ninguna espera al navegador retiene la pantalla.
- En QEMU no hay modelo para el agente. El arranque y las pruebas de siempre pasan (`test-rapido`, `ci-nucleo`, `github_check`);
  el efecto real se verá con `escritorio latencia` (806 y 809) en el ThinkPad.
