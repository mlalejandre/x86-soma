# Parche 505 · Ventanas fluidas: apartar como un genio, cerrar en una gota, arrastre de gelatina; desplazamiento del Procesador

Peticiones del propietario:
- «Animaciones de minimizar y restaurar. Se debe animar la ventana de forma similar al efecto Aladino, pero más orgánico según el
  estilo Caelestia, como si fuese un fluido que se pega y se despega de la barra.»
- «Una animación cuando se cierre una ventana, algo así como un colapso de la ventana en una gota gelatinosa, como una piedra que
  cae en un estanque con olas que deforman; y, si no consume demasiados recursos, el movimiento de las ventanas debe ser algo
  gelatinoso, más orgánico, no un bloque sólido.»
- «Cuando se entrega un proyecto maquetado al usuario falla el scroll de la ventana del Procesador.»

## Apartar y traer: el genio fluido

- **Apartar** (el botón –, Esc o «Apartar» del menú de la ficha): de la ficha de la barra sale un hilo hacia la ventana. Su borde
  cercano se pega a la barra y la ventana se estrecha hacia su ficha con una curva en S. Donde toca la barra, la unión se abre
  con una curva como la de los cajones del 503, y el resto de la ventana se escurre dentro. Dura 340 ms.
- **Traer** (clic en la ficha, Todo lo abierto, Alt+Tab, «Traer»): lo mismo al revés. La ventana brota de su ficha y, al final, su
  borde se despega de la barra dejando un hilo que adelgaza hasta romperse. Dura 380 ms.
- Con la barra abajo, todo va hacia abajo.

## Cerrar: la gota que cae al estanque

Al cerrar (× o «Cerrar»), la ventana se recoge en una gota: se redondea, tiembla como gelatina (se ensancha y se estrecha unas
tres veces mientras encoge) y tiene un brillo arriba. Después cae un poco estirándose y, al tocar el fondo, levanta dos ondas que
deforman lo que hay debajo (el fondo de pantalla o las ventanas de detrás), con un brillo tenue en la cresta. Dura 600 ms. Una
ventana con cambios sin guardar avisa antes, como siempre.

## Arrastrar: gelatina

Al arrastrar una ventana por su título, lo que queda lejos del punto por el que se agarra se queda atrás y vuelve con un muelle
amortiguado. Si se mueve deprisa a un lado, la parte de abajo se inclina hacia el otro; si se mueve en vertical, se estira o se
encoge. Al soltarla tiembla un instante (como mucho 450 ms) hasta quedarse quieta y se vuelve a pintar de verdad.

**Lo que cuesta.** Al empezar a arrastrar se guarda una copia del escritorio sin la ventana y otra de la ventana. En cada paso
solo se repone la zona tocada y se copian las filas de la ventana desplazadas: no se vuelve a pintar ninguna aplicación ni el
escritorio entero. Por eso cada paso del arrastre **cuesta menos que antes** (antes se repintaba todo cada 16 ms). Memoria
mientras se arrastra: la copia del escritorio (8 MiB a 1920×1080) y la de la ventana. Se liberan al soltar.

No hay gelatina con transparencia de ventanas (Ajustes > Apariencia por debajo de 100 %), al arrastrar una maximizada hasta que se
suelta de su sitio, ni mientras se ofrece una columna: ahí el arrastre es el de siempre.

## Apagarlo

- `escritorio movimiento off` (498) quita todo esto: apartar, traer y cerrar al momento, y arrastre rígido.
- `escritorio gelatina off` quita solo la gelatina del arrastre (`on` la vuelve a poner).

## El Procesador con un documento maquetado

Al girar la rueda sobre un documento maquetado (HTML o LaTeX, el que entrega el agente con `documento …` o el que se abre con
`documento abrir`), la vista se desplazaba un instante, pero el escritorio volvía a poner enseguida la imagen guardada de la
ventana. La vista de maquetación no avisaba de que había cambiado, así que la rueda parecía no hacer nada o daba saltos. Ahora
avisa al desplazarse con la rueda o con la barra, igual que ya hacía con el teclado.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, Ajustes: botón – con ráfaga de capturas | el hilo sale de la ficha y alcanza el borde de la ventana; la ventana se va a la barra |
| QEMU, clic en la ficha de Ajustes (16 capturas) | la ventana brota de la ficha en embudo, se ensancha y al final se despega dejando un hilo que se rompe |
| QEMU, Ajustes: × (16 capturas) | se redondea en una gota que tiembla, encoge, cae y deja un anillo que se abre |
| QEMU, arrastrar el título 480 px en 8 pasos y soltar | la parte de abajo se queda atrás y vuelve con rebote; al soltar tiembla y queda bien pintada en su sitio |
| QEMU, `documento abrir /workspace/p.html` (5 páginas) + rueda | antes: la vista volvía a la página 1 en el siguiente fotograma; ahora se queda donde se ha desplazado |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint): 14 bien, ninguna falla |

Archivos: `src/ui/gui_gelatina.c` (nuevo), `src/ui/gui_horizonte.c`, `src/ui/gui.c`, `src/ui/gui_medidas.c`,
`src/apps/layout.c`, `src/agent/shell_apps.c`. Marcas: `SOMA_505_GENIO`.
