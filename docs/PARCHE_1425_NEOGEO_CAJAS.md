# Parche 1425: cajas por dibujo y personajes de más de 15 colores

<!-- SOMA_1425_NEOGEO_CAJAS -->

Va encima del 1424. Son las dos cosas que más limitaban a quien quisiera hacer un juego de lucha o un personaje grande.

## Las cajas de cada dibujo

Hasta ahora un personaje tenía una caja de cuerpo y una de golpe para todos sus dibujos. Ahora cada dibujo puede tener las suyas:

```
cuerpo: 9 4 14 28        la de siempre: con lo que choca, y por donde le dan si el dibujo no dice otra cosa
golpe: 24 12 8 8         por donde salen las balas, y donde pega si el dibujo no dice otra cosa
cuerpo 5: 12 10 10 22    en el dibujo 5 (agachado), le pueden dar solo por aquí
golpe 6: 24 12 14 6      en el dibujo 6 (el brazo estirado) pega por aquí
golpe 5: no              y en el 5 no pega
```

- Los números van hasta 255, y una caja de golpe puede salirse del dibujo.
- Con el suelo, las paredes y las plataformas choca siempre la de `cuerpo:`. Así un personaje no se cuela por un hueco al agacharse.
- Las cajas se dan la vuelta con el personaje cuando mira a la izquierda.
- Un enemigo sin balas pega con su caja de golpe mientras hace `anim ataca`, en los dibujos que la tengan. Antes solo podía hacer daño tocando.
- En el estudio, en **Animaciones**, «Solo este dibujo» hace que la caja que se mueve sea la del dibujo que se ve.

En el motor, cada actor lleva `caja`, las del dibujo que tiene puesto (`struct Caja`, ocho bytes). `_se_tocan()` y los golpes las usan.

## Personajes de más de 15 colores

Un personaje con más de 15 colores perdía los que sobraban. Ahora se reparte como los fondos: cada casilla de 16x16 lleva su paleta, hasta ocho
por personaje. El informe dice cuántas usa, y el editor de dibujo también. Si alguna casilla tiene más de 15, o hacen falta más de ocho paletas,
se juntan los más parecidos, como antes.

`pinta()` mira `_pinta_tabla` (la paleta de cada casilla) si se le pone antes de llamarla. Los personajes de una sola paleta van por el camino de
siempre y no gastan más.

## De paso

- Las paletas que se cambian en un cuadro hacen cola: van 64 en cada fin de cuadro y las demás en el siguiente. Antes, a partir de la 64 se perdían sin
  avisar. Una paleta que ya está en la cola no se apunta dos veces.
- En la ROM de calibración, las vueltas de un cuadro admiten una de más o de menos: se cuentan mirando la línea, y el resultado bailaba según en qué
  punto de la línea empezara la cuenta.
- El explorador de niveles pregunta al motor cuánto ocupa un actor (`_robot_tam`), en vez de llevarlo escrito.
- Un actor ocupa 50 bytes (eran 38).

## Pruebas

`tests/test_ng_1425.c`: un personaje de cuarenta colores se ve con los cuarenta, del derecho y en espejo; el héroe pega solo en el dibujo que
tiene caja de golpe; a un enemigo con la caja en los pies no le llega un golpe alto; un enemigo sin balas pega en su segundo dibujo y vuelto
hacia el jugador; las cajas mal escritas se dicen; y en el estudio se mueven, se quitan y se guardan las cajas de un dibujo.

## Sin verificar

No está probado en una consola real.
