# Parche 794: el dock, una solapa que sale del borde

Marca: `SOMA_794_DOCK_SOLAPA`. Pedido el 14-12: el dock del 772 gustaba, pero su aspecto (una pastilla de cristal en la esquina) no
era el del escritorio al estilo de Caelestia. Tenía que ser una solapa que se despliega desde abajo, igual que el Calendario, Ajustes
o el Monitor salen de la barra de arriba (507, 568).

## Lo que cambia

- El dock es una **solapa del color de la barra** en la **esquina derecha**, pegada al borde de abajo y al de la derecha (arriba a
  la derecha si la barra va abajo). La esquina de fuera es redonda y las dos uniones (con el borde de abajo, a su izquierda, y con
  el de la derecha, encima) se curvan hacia fuera, como en los cajones de la barra: parece que la esquina de la pantalla se
  estira.
- **Sale creciendo desde el borde** y vuelve a él al esconderse (180 ms, frenando al final, como los cajones; sin animación si
  «movimiento» está apagado).
- **Escondido** (con «Ocultar si una ventana lo tapa» u «Ocultar automáticamente») queda una **pestaña pequeña** con un asa en el
  borde, bajo el centro de la solapa. Acercar el ratón a la pestaña o al borde, a lo ancho de la solapa, la saca.
- Los iconos van sin baldosa: al pasar el ratón sale el resalte de los botones de la barra, el icono crece un poco y sale su nombre.
  Una rayita azul bajo la aplicación de delante y un punto bajo las demás abiertas, del lado del borde.
- Su menú (clic derecho) y el nombre al pasar el ratón también llevan el color de la barra.

Todo lo demás del 772 sigue igual: lanzadores, Papelera, arrastrar desde el panel de SOMA, cambiar de sitio y quitar, los tres modos
y `/etc/escritorio.conf`.

## Cómo está hecho

- `src/ui/dock_geom.h`: `dock_geom` la pone a la derecha, pegada a los bordes; `dock_pestana` (la pestaña escondida); `dock_llama` (el borde a lo
  ancho de la solapa, o la pestaña) y `dock_cerca` (el ratón sigue cerca: no se esconde).
- `src/ui/gui_dock.c`: `dock_forma` dibuja la solapa con `hz_cj_curva` y `HZ_BARRA_FONDO` (las de los cajones de
  `gui_horizonte.c`; en la esquina, la segunda curva va encima, contra el borde derecho) y deja el recorte en lo que asoma; la animación usa `hz_cj_suave`. `dock_dibuja` pone el tema del escritorio y
  devuelve el recorte que había.

## Pruebas

- `tests/test_dock_794.c` (en `make test`): a la derecha y pegada a los bordes (con la barra arriba y abajo), cabe con 12 lanzadores en
  1366 px, la pestaña, cuándo la llama el ratón y cuándo sigue cerca. `tests/test_dock_772.c` y `.py`, puestos al día.
- `tests/prueba_dock_772.py` (a mano, QEMU), con los sitios nuevos: todo lo del 772 sigue funcionando y las capturas muestran la
  solapa, el nombre, la rayita de la aplicación de delante, el menú y la pestaña escondida.
