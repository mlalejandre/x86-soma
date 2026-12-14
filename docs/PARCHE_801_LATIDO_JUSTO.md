# Parche 801: el latido del escritorio solo recompone lo que hace falta

Marcador: `SOMA_801_LATIDO_JUSTO`. Segundo de la tanda de la auditoría del escritorio, guiado por lo que midió el 800.

## Qué pasaba

El latido del escritorio (cada 33 ms) mira una firma de todo lo que decide el dibujo (ventanas, versiones de su contenido, ratón,
teclado...). Si es la misma que la del último latido completo, solo repinta la barra; si no, recompone la pantalla entera: fondo,
sombras, marcos y el cuerpo de cada ventana. `make banco-escritorio` (800), con la Juegoteca delante y el ratón moviéndose por ella,
encontró tres cosas que hacían que la firma no se pareciera nunca:

1. **El ratón, en su punto exacto.** Cualquier movimiento del ratón cambiaba la firma, aunque estuviera dentro de una ventana, donde
   el escritorio no dibuja nada según dónde esté: recomposición entera cada 33 ms mientras se movía.
2. **Una Terminal abierta detrás de otra ventana.** Para pintarla, el latido elige su sesión y después la devuelve, y elegir sesión
   subía la versión de la Terminal (`term_ui_select`). Además, su versión mezclaba cuál era la sesión activa. Resultado: con una
   Terminal abierta y otra ventana delante, la firma cambiaba en cada latido, **el escritorio se recomponía entero 30 veces por
   segundo sin parar**, y la copia guardada de la Terminal no servía nunca, así que se pintaba entera en cada recomposición.
3. **La ventana de arriba, pintada dos veces.** Cuando una aplicación se repinta sola (un clic, la rueda, su tic, un cuadro del
   juego), su versión cambia, y el latido siguiente lo veía como un cambio: recomponía el escritorio y la volvía a pintar.

## Lo que cambia

- **El ratón dentro del cuerpo de una ventana** cuenta en la firma como «dentro de tal ventana», no como un punto. Lo que el escritorio
  dibuja según el ratón (los botones del título, las pestañas de una pila, la barra, el aviso de Deshacer) cae fuera del cuerpo; con
  el aviso de Deshacer a la vista se sigue usando el punto exacto.
- **La Terminal:** elegir sesión ya no sube su versión (una sesión nueva sí), y su versión cuenta lo escrito en cada sesión, sea o
  no la activa.
- **La ventana de arriba al día** (`hz_lq_arriba_pintada`): todas las ventanas se pintan ya por un solo sitio (800). Si la de
  arriba se acaba de pintar entera, y eso es lo único que cambió desde el último latido completo (la firma con su versión de
  entonces es la misma), la firma se pone al día y el latido siguiente pinta solo la barra. No se hace si el dock cae encima de esa
  ventana: el dock es lo único que el latido pinta sobre las ventanas después de ellas fuera de la barra. Lo que se dibuja dentro de
  la barra (el aviso de Deshacer, los globos) se repinta en todos los latidos.
- **Para saber por qué:** `escritorio latido` dice cuántas veces la ventana de arriba ya estaba al día, por qué no lo estuvo
  cuando no, por qué el último latido tuvo que ser completo y dónde está el ratón. `escritorio medir` añade los latidos
  (completos, solo de la barra, al día).
- **`escritorio raton X Y [rueda N]`** (para las pruebas): lleva el puntero a un punto y gira la rueda como lo haría un ratón USB.
  `make banco-escritorio` mueve así el ratón (antes lo movía el monitor de QEMU, y el puntero acababa en el borde), y con
  `BANCO_ARGS=--compara` compara la pantalla que dejan los atajos con la de un latido completo.

## Lo medido

`make banco-escritorio` (QEMU, dos núcleos; la Juegoteca delante, 30 s de ratón y rueda por ella), el mismo uso con el código del
800 y con este:

| | 800 | 801 |
|---|---:|---:|
| Núcleo 0 ocupado por el escritorio | 98,6 % | 79,2 % |
| Trabajo medio de cada vuelta del escritorio | 49,2 ms | 22,9 ms |
| Vueltas por segundo | 20 | 34 |
| Vueltas de más de 50 ms | 426 | 64 |
| Recomposiciones enteras | 439 (17,5 s) | 62 (2,8 s) |
| Latidos solo de la barra | casi ninguno | 290 |
| La Terminal de detrás, repintada | 439 veces | 0 |

Lo que queda casi todo es pintar la propia Juegoteca (unos 11 ms en QEMU cada vez), que se repinta porque cambia de verdad
(la tarjeta bajo el ratón, el desplazamiento suave).

## Pruebas

- `make banco-escritorio BANCO_ARGS=--compara`: la pantalla que dejan los atajos es **idéntica punto a punto** a la de un latido
  completo, fuera de la barra (en la barra cambian solos el orbe y el reloj).
- `make pixeles-check` con las 33 aplicaciones.
- `tests/test_esc_medida_800.c` (+1): los latidos en el informe.
- `make test` (la Terminal: `test_term*`), `make ci-nucleo`.
