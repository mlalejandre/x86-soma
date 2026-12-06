# Parche 518 — Con muchas ventanas abiertas, el escritorio ya no va a tirones

<!-- SOMA_518_SOMBRAS -->

Primer arreglo de la caza de fallos en QEMU (plan en el mensaje del parche).

## El fallo

Con 10 ventanas abiertas, el escritorio recomponía la pantalla 5 veces por segundo y cada vez tardaba ~100 ms: el ratón y las
teclas esperaban hasta 280 ms varias veces por segundo. La mitad de ese tiempo (51 ms de 104) eran **sombras de las ventanas**:
la máscara de cada sombra era del tamaño de la ventana (más de un millón de bytes para una ventana grande) y la caché solo
guardaba 6; con 10 ventanas (11 sombras, la activa lleva dos) se expulsaban unas a otras y **se recalculaban todas en cada
fotograma**.

## El arreglo

- `fb_draw_box_shadow` (src/drivers/fb.c): la sombra de una caja redondeada son cuatro esquinas iguales y bordes rectos con el mismo
  perfil, así que la máscara se calcula para una caja mínima ((2K+1)², K = desenfoque + radio, unos pocos KB) y al pintar cada
  píxel se lleva a su esquina, a su borde o al centro. Ya no depende del tamaño de la ventana: todas las ventanas comparten la
  misma máscara (dos o tres en total) y no se recalcula nunca más. El resultado es **idéntico píxel a píxel** al de antes
  (comprobado en 82,5 millones de píxeles: 1296 combinaciones de ancho, alto, radio, desenfoque y spread, 0 diferencias).
- Diagnóstico para seguir buscando:
  - `escritorio latencia` dice además cuántas recomposiciones enteras hubo, cuánto tardó la más lenta y desde qué archivo y
    línea se pidieron.
  - `orbe` separa, dentro de «marcos», las sombras y los marcos con su título.

## Medidas (QEMU, 1920×1080, 10 ventanas abiertas: navegador, Wikipedia, archivos, noticias, correo, textos, Paint, partituras, monitor, calculadora)

| | antes | después |
|---|---|---|
| Sombras por fotograma | 51,6 ms | 8,9 ms |
| Fotograma entero | 104,6 ms | 58,3 ms |
| El escritorio se recompone | 5 veces/s | 10 veces/s |
| Vueltas del escritorio de 100 ms o más (en 8 s) | 15 | 4 |
| La más lenta | 280 ms | 113 ms |

## Pruebas

| Prueba | Resultado |
|---|---|
| Comparación de la máscara nueva con la antigua (programa aparte, mismas fórmulas) | 82 514 040 píxeles, 0 distintos |
| En QEMU: 13 aplicaciones abiertas, sombras de la activa y de las de detrás | se ven igual |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades, fuentes): 24 bien, ninguna falla |

No probado en el ThinkPad.
