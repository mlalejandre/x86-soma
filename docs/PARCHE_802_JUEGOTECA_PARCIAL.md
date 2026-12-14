# Parche 802: la Juegoteca repinta solo lo que cambia

Marcador: `SOMA_802_JUEGOTECA_PARCIAL`. Tercero de la tanda de la auditoría del escritorio. Tras el 801, lo que más pesaba era la
propia Juegoteca. Con el ratón encima, se repintaba entera cada vez que cambiaba la tarjeta bajo el ratón y en cada paso del
desplazamiento suave, y pintarla entera cuesta unos 24 ms en QEMU.

## Qué hace

Cuando lo único que cambió desde el último pintado es el ratón o la posición de la rejilla (rueda, deslizamiento o arrastre de su
barra), Consolas no se repinta entera (`md_app_render_parcial`):

- **La rejilla se desplaza moviendo lo que ya está en pantalla** (`fb_mueve_v`, en `fb.c`). Después se pinta la franja que
  aparece, con 40 puntos de margen para las sombras. Al subir, también se pinta la franja de abajo, porque la fila que sale por
  abajo deja de dibujarse y su sombra con ella. Además se repinta el tirador de la barra.
- **Del ratón, solo las zonas que cambian.** Al pintar, cada elemento que se dibuja distinto según el ratón apunta dónde mira y
  qué pinta: los botones que se iluminan, las barras que se ensanchan y las tarjetas que se levantan con su sombra (`zs_pon`).
  Se repintan las que tenían el ratón antes o lo tienen ahora, y en la rejilla, donde quedaron tras moverla.
- **Cada trozo se pinta como la ventana entera**, pero debajo de un límite de recorte (`fb_clip_limite`, del 519). Sale lo mismo
  que pintándola entera por construcción: el mismo código y el mismo estado, solo que lo de fuera del trozo no llega a la pantalla.
  Para que sea barato, mientras se pinta un trozo, el texto, los iconos y las carátulas que caen enteros fuera no se preparan
  (`pp_fuera`).
- **Las zonas de clic salen iguales.** `hit()` apunta lo que se ve según el recorte, y con el límite puesto se perderían las de
  fuera del trozo. `fb.c` guarda ahora también el recorte pedido antes del límite (`fb_get_clip_logico`); `hit()`, `clip_mete`
  y los campos de texto (`tfr`) usan ese.

Se pinta entera cuando cambió cualquier otra cosa: cada `++g_ver` que no viene del ratón ni de la rejilla, la tarjeta del cursor
del mando, un mensaje, el globo de ayuda, una carátula que acaba de llegar o una lista nueva. También si al pintar cambió la
disposición (por si acaso; en las pruebas, nunca). Y solo se usa si Consolas es la ventana de arriba y el dock no cae encima
(`her_md_parcial` en `gui.c`). Con la ventana translúcida no se mueve nada, porque su mezcla se hace en el mismo búfer: entonces
se pinta la rejilla entera, que sigue siendo menos que la ventana.

## Lo medido

`make banco-escritorio` (QEMU, dos núcleos, la Juegoteca delante, 30 s de ratón y rueda), con la misma imagen y
`megadrive parcial off` o `on`:

| | sin trozos (como el 801) | por trozos |
|---|---:|---:|
| Núcleo 0 ocupado por el escritorio | 83,9 % | 40,9 % |
| Trabajo medio de cada vuelta | 30,3 ms | 4,5 ms |
| Vueltas por segundo | 28 | 92 |
| Vueltas de más de 50 ms | 110 | 49 |
| Tiempo pintando Consolas | 24,3 s | 9,2 s |
| Juegoteca entera / por trozos | 23,7 ms | 6,8 ms |

## Pruebas

- **En el núcleo, contra la ventana entera:** `megadrive parcial comprueba` pinta la ventana entera después de cada repintado por
  trozos y compara punto a punto (sin contar las cuatro esquinas, que el escritorio redondea al volcar).
  `make banco-escritorio BANCO_ARGS="--compara --antes 'megadrive parcial comprueba'"`: 649 comprobadas, 0 distintas, y la
  pantalla final es idéntica a la de un latido completo fuera de la barra.
- `tests/test_mdapp_372.c` (+3): 600 pasos de ratón, rueda y deslizamiento al azar sobre 6.000 ROM. Cada repintado por trozos
  (571) se compara punto a punto con pintarla entera: 0 distintos. Las zonas de clic también salen iguales.
- `make pixeles-check` con las 33 aplicaciones.
- `megadrive parcial [on|off|comprueba|reinicia]`: cuántas veces se pintó entera y por trozos, cuánto costó cada una y lo
  comprobado. `make banco-escritorio` lo enseña al acabar, y `BANCO_ARGS="--antes ORDEN"` añade órdenes antes de medir.
