# Parche 945: los docks escondidos salen y se meten con suavidad y cuando toca

<!-- SOMA_945_DOCKS_SUAVES -->

La barra (938) y el dock (772) se esconden cuando una ventana los tapa y salen al acercar el raton. Pedido por el autor: que esa
aparicion sea firme, suave y a prueba de fallos.

## Lo que fallaba

- **Saltos.** Si el raton volvia a medio camino, la animacion empezaba otra vez desde el principio: la solapa, medio fuera, se
  escondia de golpe y volvia a salir.
- **El dock salia sin llamarlo.** Escondido, bastaba pasar el raton por el sitio que ocupa a la vista (unos 60 px desde el borde),
  y tapaba lo que se iba a pulsar en la ventana.
- **La barra tapaba el boton de cerrar.** El de una ventana maximizada queda justo debajo de la solapa del reloj: al llevar el
  raton deprisa a la esquina, la solapa salia encima.
- **Dependia de que el raton se moviera.** Con el raton quieto (una ventana que se abre o se cierra debajo), una solapa podia
  quedarse fuera o no salir hasta moverlo.
- **Con el dedo**, la barra salia al tocar cerca del borde y el dock no.

## Que cambia

- `hz_anim_frac` y `hz_anim_dur` (`horizonte_geom.h`): al darse la vuelta sigue desde donde estaba y tarda lo que le queda.
- `hz_espera_borde`: hay que quedarse 140 ms en el borde, y sin el boton pulsado (arrastrar algo de una ventana hasta el borde ya
  no los saca). Mientras se espera, el escritorio lo mira cada 15 ms, no cada 120.
- El dock escondido solo se llama desde el borde o su pestana.
- `hz_barra_tick` y `dock_tick` miran donde esta el raton aunque no se mueva.
- `dock_toque`: tocar con el dedo a menos de 24 px del borde saca el dock, como la barra.

## Pruebas

- `tests/test_docks_suaves_945.c`: darse la vuelta en cualquier momento, sin saltos; la duracion; la espera en el borde. Comprueba
  tambien que con la cuenta de antes el salto era de mas de la mitad del recorrido.
- `tests/test_docks_suaves_945.py` (9 comprobaciones): la barra y el dock usan esas funciones.
- En QEMU, con la Calculadora maximizada: pasar 60 ms por la esquina y bajar a la X (no sale nada), quedarse arriba (sale), irse
  (se mete), acercarse al dock sin llegar al borde (no sale) y llegar (sale).
- Con el dedo no se ha podido probar en QEMU: falta verlo en el T480s.
