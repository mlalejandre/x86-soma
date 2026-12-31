# Parche 1605: con ventanas translúcidas, el escritorio quieto deja de trabajar

<!-- SOMA_1605_LATIDO_TRANSLUCIDO -->

Va encima del 1604. Es el primer parche de la fase C de [GRAFICA_PLAN.md](GRAFICA_PLAN.md) (que el escritorio solo trabaje cuando algo cambia), y sale directamente de lo que midió el banco del 1601.

## Qué pasaba

La escena 6 del banco son cinco ventanas translúcidas (opacidad 85 %) sin tocar nada. En QEMU daba esto:

- recomponer el escritorio entero: 126 veces en 6 segundos, 27 ms cada una;
- el núcleo 0 ocupado por el escritorio: el 60 % del tiempo.

Con las mismas ventanas opacas, el 6 %. Y en pantalla lo único que cambiaba era el orbe del botón de SOMA, que gira.

La causa: cuando nada más ha cambiado, el latido solo repinta la barra (545), y si la barra dice lo mismo, solo recompone el botón de SOMA (949). Pero con cualquier transparencia ese atajo se saltaba y se recomponía el escritorio entero, treinta veces por segundo, para mover el orbe. Y también cuando el botón estaba escondido por tener una ventana debajo: se recomponía todo para no pintar nada.

## Qué cambia

El atajo del 949 vale ahora también con transparencia. Recomponer por zona ya sabe de ventanas translúcidas desde el 807 y el 808 (lo que cae en la zona se mezcla siempre al volcar); aquí solo se deja de excluirlas.

No cambia nada más: si la barra cambia (la hora, una ficha, el ratón encima), si hay un rótulo o una vista previa a la vista, o si se está arrastrando algo, se recompone como antes.

## Lo que se gana

Medido en QEMU con `escritorio banco`, escena 6:

| | Antes | Ahora |
|---|---|---|
| Núcleo 0 ocupado por el escritorio | 59,6 % | 6,2 % |
| Recomponer, de media | 27,2 ms | 1,6 ms |
| Volcar a la pantalla, de media | 4,4 ms | 0,7 ms |

Las demás escenas no cambian. Son tiempos de máquina virtual: en el portátil serán menores en los dos lados, pero la proporción debería parecerse. Es consumo en reposo, que es de lo que más pesa con batería.

El orbe sigue yendo a unos 21 fotogramas por segundo con transparencia (con ventanas opacas, a 30): el ritmo del latido se calcula con lo que costó el último latido completo. Eso es del reloj de fotogramas, el siguiente paso de la fase C.

## Cómo se comprueba

- `escritorio zona orbe off` vuelve a lo de antes; `escritorio zona orbe on` lo pone. `escritorio zona` dice cuántos latidos han ido así.
- `escritorio zona comprueba` compara cada recomposición por zona con recomponer entero. Ahora compara también la franja del botón de SOMA, sin el hueco del orbe (que gira solo entre las dos). `escritorio zona comprueba off` la quita (antes no se podía quitar).
- Orden nueva para las pruebas: `escritorio banco lleva X Y` coge la ventana de delante por el título y la lleva, como con el ratón, a ese sitio. No había ninguna orden que moviera una ventana.

## Pruebas

- `tests/test_orbe_1605.py`: que el atajo ya no excluye la transparencia y que lo demás sigue como estaba.
- `tests/prueba_orbe_1605.py`, en QEMU, minuto y medio. Tres ventanas translúcidas, con la de delante llevada justo debajo del botón de SOMA para que su borde caiga dentro de la franja que se recompone (el caso difícil: la ventana activa se mezcla al volcar):
  - el latido del orbe va por zona y ninguna zona falla;
  - el escritorio ocupa el núcleo menos de la mitad que con lo de antes (7 % contra 49 %);
  - `escritorio zona comprueba` durante 12 segundos: unos 340 latidos, **ningún punto distinto**, ni en la franja del botón ni en el resto;
  - la foto de la pantalla de QEMU es igual punto a punto con el camino nuevo y con el de antes; lo único que cambia entre fotos es la hora de la barra al pasar el minuto.

## Lo que no he podido probar

- Con una ventana justo debajo del botón de SOMA, el botón se esconde, y con el ratón encima sale un rótulo: en los dos casos no hay zona que recomponer o se va por lo de antes. No he encontrado forma de tener el botón a la vista con una ventana translúcida entera debajo; el caso probado es el de la ventana que lo toca por abajo.
- La barra abajo y los cajones abiertos van por el mismo código que con ventanas opacas, que lleva en uso desde el 949, pero aquí no se han pasado con transparencia.
- Nada en el T480s.
