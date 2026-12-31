# Parche 1607: el ritmo del escritorio y la barra por franjas

<!-- SOMA_1607_RITMO -->

Va encima del 1606. Fase C de [GRAFICA_PLAN.md](GRAFICA_PLAN.md): que lo que se dibuja vaya a un ritmo que dependa de lo que cuesta de verdad.

## Qué pasaba

1. **El orbe iba más lento con ventanas translúcidas** (unos 22 fotogramas por segundo; con opacas, 30). El plazo entre latidos sale de lo que costó la última recomposición entera, aunque el latido que toca solo vaya a mover el orbe.
2. **Pasar el ratón por la barra recomponía el escritorio entero** en cada latido, en cada cambio de rótulo y, con transparencia, en cada movimiento.
3. **Mientras una solapa de la barra salía o se escondía** se recomponía todo en cada vuelta del bucle, sin ritmo.
4. **El primer fotograma de cada rótulo de la barra se veía cortado** por abajo. Lo encontró `escritorio zona comprueba` al probar lo anterior; ya pasaba antes.

## Qué cambia

- Con todo quieto, el latido va cada 33 ms. En cuanto uno recompone entero, vuelve el plazo de lo que cuesta: el reparto de procesador con las aplicaciones no cambia.
- La barra recompone solo su franja, también con transparencia, al resaltar, al cambiar o quitar un rótulo y en la animación de las solapas (a ritmo de fotograma, con un cuadro final siempre).
- Con el ratón en la barra, la franja incluye el sitio del rótulo.
- Lo que sale de la franja (la vista previa, el aviso de Deshacer) se sigue recomponiendo entero.

## Lo que se gana

Medido en QEMU con cuatro ventanas abiertas, antes y después de este parche:

| | Antes | Ahora |
|---|---|---|
| Pasar el ratón por la barra: núcleo 0 ocupado | 41 % | 18 % |
| Lo mismo con ventanas translúcidas | 92 % | 34 % |
| Orbe con ventanas translúcidas quietas | 22 fps | 30 fps |

El orbe más rápido no ha subido el consumo en reposo de forma apreciable (del 5,5–6,3 % al 6,4 % de un núcleo). Tapar y destapar la barra con una ventana cuesta lo mismo que antes: casi toda la animación pasa mientras se arrastra, y ahí ya mandaba el 1606.

## Interruptores

`escritorio zona off` recompone siempre entero. `escritorio zona orbe off` quita la parte de la transparencia. `escritorio zona` dice cuántas veces ha salido la barra por franjas y cuántas entera.

## Pruebas

- `tests/test_ritmo_1607.py`: las reglas, en el código.
- `tests/prueba_ritmo_1607.py`, en QEMU, dos minutos, con ventanas opacas y translúcidas: la franja y el resto del escritorio iguales que recomponiendo entero, sin un punto distinto; y las fotos con un rótulo, con la barra tapada y otra vez a la vista, iguales que con `escritorio zona off`.
- Mientras una solapa se mueve, su franja no se compara: va por el reloj y entre los dos pintados avanza. Se compara el cuadro final.

## Lo que queda

- Casi todas las aplicaciones suben su versión con cada movimiento del ratón, aunque esté fuera de su ventana, y eso hace recomponer su zona. Es del paso «todas las aplicaciones avisan de sus cambios».
- La barra abajo va por el mismo código, pero aquí no se ha probado.
- Nada probado en el T480s.
