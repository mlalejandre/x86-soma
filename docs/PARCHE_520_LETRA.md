# Parche 520 — Letras bien espaciadas: colocación al cuarto de píxel

<!-- SOMA_520_LETRA -->

Punto 3 del plan de la caza de fallos.

## El fallo

Cada letra se colocaba en el píxel entero más cercano a donde dice su avance. Con avances fraccionarios (casi todos), el hueco
entre letras variaba hasta un píxel entero y se veían palabras «rotas» («car dillo», «comi a»), sobre todo con letra pequeña y con
las fuentes con serifa del parche 517.

## El arreglo

- El rasterizador (`src/fonts/vfont.h`) puede dibujar un glifo desplazado 0, ¼, ½ o ¾ de píxel (`vf_get_fase`); la caché de glifos
  distingue las cuatro versiones.
- `wf_draw` (la letra de la interfaz, los documentos y la web) coloca cada letra en el cuarto de píxel más cercano: el error baja
  de ½ píxel a ⅛ como mucho. Los anchos medidos no cambian (siguen siendo la suma de avances en 1/64 de píxel), así que no se
  mueve ninguna maquetación.
- El texto monoespaciado sigue en su rejilla de píxel entero.
- Como caben hasta cuatro versiones de cada glifo, la caché de la letra de la interfaz pasa de 512 a 2048 glifos (1,5 MB).

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_letra_520` (nueva): 16 «l» seguidas de 11 a 17 px: salen las fases que tocan (avance fraccionario → varias máscaras); la misma fase sale de la caché; el monoespaciado sigue igual; el ancho de Liberation Sans 16 px sigue siendo 20279/64 | 24 comprobaciones, 0 fallos |
| `test_fuentes_517`, `test_font_184` | sin fallos |
| En QEMU: el mismo texto en Gelasio en el procesador de textos, antes y después | los huecos entre letras, iguales |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades, fuentes, letra): 25 bien, ninguna falla |

No probado en el ThinkPad.
