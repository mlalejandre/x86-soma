# Parche 504 · Tema claro en las ventanas, Apariencia al momento y las pruebas del orbe

Peticiones del propietario: «las ventanas en la parte superior de modo claro se ven extrañas» y «la aplicación Apariencia no
cambia la apariencia del escritorio cuando se selecciona una u otra opción y no aparece hasta que se acepta; además ralentiza el
sistema mientras se está usando».

## Qué pasaba

- **La franja oscura arriba de cada ventana con el tema claro.** El tema claro (502) cambia los colores en las primitivas de
  dibujo de `fb.c`, pero se escaparon dos: el rectángulo redondeado relleno y su contorno (`fb_fill_rounded_rect` y
  `fb_draw_rounded_rect`). Con ellos se pinta la barra de título de las ventanas, el elemento elegido del menú de Ajustes y
  algunos botones: salían con el color oscuro de siempre.
- **Apariencia no cambiaba nada hasta cerrarla.** Al elegir un fondo o un tema, la tarjeta solo apuntaba la elección; se
  aplicaba al salir. Además, la barra guardada no tenía en cuenta el tema: con la tarjeta abierta seguía del color de antes.
- **Iba lenta.** Mientras la tarjeta estaba abierta, cada movimiento del ratón volvía a poner la pantalla entera y a oscurecerla
  con el velo (8 MiB de píxeles mezclados a 1920×1080 en cada paso).
- **La CI fallaba en `pruebas-lcm`** desde el 491: tres pruebas del orbe (`test_orbe_259`, `test_orbe_259_nucleo` y
  `test_orbe_266`) llamaban a una función que el 491 quitó y no conocían la parada segura de la cola (496).

## Qué cambia

- `fb.c`: los dos rectángulos redondeados pasan por el tema como el resto. Con el tema oscuro no cambia nada.
- Apariencia (clic derecho en el escritorio o panel de SOMA > «Fondo de pantalla y tema»): al pulsar un fondo o «Claro» /
  «Oscuro» se aplica **en el momento** y la tarjeta sigue abierta encima, para comparar. La barra se vuelve a pintar al cambiar
  de tema.
- Las superficies de Horizonte (menús, tarjetas) guardan **una sola vez** la pantalla con el velo ya puesto. La tarjeta de
  Apariencia avisa de la zona que ocupa, y en cada paso solo se repone y se vuelca esa zona. Lo que cuesta cada movimiento del
  ratón pasa de la pantalla entera al tamaño de la tarjeta.
- Las tres pruebas del orbe vuelven a compilar con `-Werror`: definen la parada de la cola como vacía y la ayuda del arrastre
  que quitó el 491.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, `escritorio tema claro` + Ajustes | la barra de título de la ventana, clara (antes, franja azul oscura); el menú lateral y los botones, en claro |
| QEMU, tema claro, Apariencia: clic en «Aurora» | el fondo cambia al momento detrás de la tarjeta, que sigue abierta |
| QEMU, con la tarjeta abierta: «Oscuro (noche)» | escritorio, ventana y **barra** pasan a oscuro al momento (antes la barra quedaba clara) |
| `make pruebas-lcm` | antes: error de compilación en `test_orbe_259`; ahora: los 5 grupos bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint): 14 bien, ninguna falla |

Archivos: `src/drivers/fb.c`, `src/ui/gui_horizonte.c`, `src/ui/gui_fondo.c`, `tests/test_orbe_259.c`,
`tests/test_orbe_259_nucleo.c`, `tests/test_orbe_266.c`. Marcas: `SOMA_504_APARIENCIA`.
