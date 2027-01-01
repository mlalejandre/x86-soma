# Parche 1627: preguntar al panel qué sabe hacer

<!-- SOMA_1627_INTEL_PANEL -->

Va encima del 1626. Es el primer paso del ahorro de pantalla, lo que queda de la fase E de [GRAFICA_PLAN.md](GRAFICA_PLAN.md).

## Para qué

Con el escritorio quieto, la gráfica le manda al panel la misma imagen 60 veces por segundo. Muchos paneles de portátil saben guardarla y repetirla solos (**autorrefresco**, PSR). Entonces la gráfica y la memoria descansan. En un escritorio que gasta 3,3 W quieto, es donde más queda por ahorrar.

Para usarlo hay que saber tres cosas del panel: si sabe, en cuánto tiempo se despierta y si al despertar hay que volver a ponerse de acuerdo con él. Solo las dice él.

## Qué hace

`pantalla panel` se lo pregunta por el canal auxiliar del cable, que va aparte de la imagen. **Solo lee**: no le cambia nada ni toca la pantalla. Si no contesta, lo dice y ya está.

`escritorio banco intel` lo pregunta también, al final. Con eso en el informe se puede hacer el parche que lo encienda. No se adelanta: depende de lo que diga, y un autorrefresco mal encendido deja la imagen congelada.

## Pruebas

`tests/test_intel_panel_1627.c`, con un panel simulado: lee bien, insiste cuando pide esperar o hay ruido, se rinde a tiempo si no contesta y no manda nada que no sea leer.
