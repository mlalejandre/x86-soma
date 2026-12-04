# Parche 499 · SOMA revisa sus dibujos con la visión antes de dártelos

Petición del propietario: «posibilidad de revisar con la visión del LLM la producción de dibujos, para que pueda corregirlos antes
de dárselo al usuario de la misma manera que puede hacer con el programador o el maquetador».

## Cómo funciona

Al pedir un dibujo («dibuja un faro al atardecer», o el botón IA de Paint), el ilustrador (el modelo) devuelve un SVG; como antes,
se comprueba que se puede dibujar y que no sale vacío. **Nuevo:** antes de pintarlo,

1. el SVG se rasteriza a 640×480 sobre blanco (tal y como quedaría en el lienzo) y se le enseña al modelo **con visión** junto con
   lo que se pidió, como revisor: ¿se reconoce lo pedido?, ¿está bien compuesto (proporciones, objetos completos, nada cortado o
   tapado sin querer, colores que se distinguen)? Contesta `VEREDICTO: BIEN` o `VEREDICTO: CORREGIR` con una lista corta de
   cambios concretos;
2. si hay que corregir, el ilustrador recibe **su SVG y la lista** y lo rehace; el nuevo se comprueba igual (si no se dibuja o sale
   vacío, se queda el anterior);
3. hasta **2 rondas**; después Paint lo pinta por pasos como siempre.

La barra de estado de Paint lo dice («La IA revisa el dibujo con su visión (1 de 2)»). Lo último que dijo el revisor queda en
`/tmp/paint_revision.txt`. Si el modelo elegido no ve imágenes, se pinta sin revisar (como antes). Se puede apagar con
`revisar=0` en `/etc/paint_ia.conf`.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, modelo de pruebas: «dibuja un faro al atardecer»; el revisor pide en la ronda 1 «falta la luz del faro» | el revisor recibe 1 imagen en cada ronda; el ilustrador recibe su SVG con los cambios; la ronda 2 dice BIEN; Paint pinta **el dibujo corregido** (con la luz) y la barra de estado enseñó «revisa el dibujo (2 de 2)» |
| `tests/test_paint_ia_maquina_292.c` (ampliada): sin visión, como antes; con visión: BIEN a la primera (2 llamadas), CORREGIR y arreglo (4 llamadas, se pinta el corregido), arreglo que no vale (se queda el primero) | 38/38 bien |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint: 14 grupos) bien, ninguna falla; x86_64 y AArch64 compilan sin avisos. La batería completa del anfitrión se pasa sobre todo junto en el 504 |

Archivos: `src/apps/paint_ia.inc`, `src/apps/paint.c`, `tests/test_paint_ia_maquina_292.c`. Marcas: `SOMA_499_PAINT_REVISA`.
