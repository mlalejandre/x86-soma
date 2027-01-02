# Parche 1648: el dictado empieza a reconocer en cada pausa

<!-- SOMA_1648_DICTADO_PAUSA -->

Casi siempre se calla uno un instante antes de soltar Alt. Ese instante se aprovecha: cuando la voz lleva 0,3 s callada, el programa (ya con el modelo cargado, 1647) empieza a reconocer lo que hay.

- Si se suelta Alt sin decir nada más, el resultado ya está hecho o a medias: la espera baja en lo que durase la pausa.
- Si se sigue hablando, se deja al momento (60 ms de voz bastan) y se descarta.

**El texto no cambia.** Lo adelantado solo se usa si, muestra a muestra, es exactamente el audio que se habría reconocido al final. Si no, se reconoce otra vez, como siempre.

A cambio, en un dictado con muchas pausas el procesador trabaja más rato.

Interruptor: `soma.dictado_pausa=off`.
