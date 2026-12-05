# Parche 510 · Animaciones que no paran el ratón, la gota cae al suelo y la gelatina se nota

Peticiones del propietario:
- «Las animaciones de minimizar, maximizar y cerrar detienen la interfaz mientras se ejecutan: no me dejan mover el ratón en ese
  medio segundo escaso. La de cerrar está bien, pero la gota se debe perder por la parte inferior de la pantalla, como si se
  cayese al suelo.»
- «No he visto el efecto gelatina al mover las ventanas.»

## El ratón, libre durante las animaciones

Apartar, traer, maximizar o restaurar, cerrar, abrir o recoger un cajón y el temblor al soltar una ventana: mientras duran, el
puntero sigue al ratón en cada paso. Un clic las termina en el acto (la ventana queda donde iba) y llega a lo que haya bajo el
puntero, como si la animación no estuviera.

## La gota cae al suelo

La ventana se recoge en la gota como antes (380 ms), pero después cae con gravedad, cada vez más deprisa y más estirada, hasta
perderse por el borde de abajo. Si la barra está abajo, por encima de ella. Donde toca el suelo levanta las ondas que deforman lo
que hay detrás.

## La gelatina, ahora visible

El muelle del 505 era demasiado duro: con un ratón de verdad, que mueve la ventana pocos píxeles en cada paso, el retraso no
pasaba de 2 px. Ahora lo lejano se retrasa 1 px por cada píxel movido y el muelle es más blando. Moviendo a una velocidad normal,
la parte de abajo de la ventana se queda unos 15 px atrás y al parar rebota hacia el otro lado. Al soltarla tiembla hasta
0,7 s. Lo que cuesta no cambia: sigue sin repintarse ninguna aplicación mientras se arrastra.

Recuerda que la gelatina no se usa con transparencia de ventanas (Ajustes > Apariencia por debajo de 100 %) ni con
`escritorio gelatina off` o `escritorio movimiento off`.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, Ajustes: clic en – y 8 movimientos del ratón mientras se aparta | el puntero avanza en cada captura mientras la ventana se va a su ficha |
| QEMU, Ajustes: × (16 capturas cada 40 ms) | gota que tiembla y cae hasta el borde de abajo |
| QEMU, arrastre de 14 px por paso (como un ratón de verdad) | la parte de abajo se queda atrás y vuelve con rebote (con el muelle del 505, a esa velocidad, no se veía) |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint): 14 bien, ninguna falla |

Archivos: `src/ui/gui.c`, `src/ui/gui_fotograma.c`, `src/ui/gui_horizonte.c`, `src/ui/gui_gelatina.c`, `src/ui/gui_cajon.c`.
Marcas: `SOMA_510_ANIM_LIBRE`, `SOMA_511_GELATINA`.
