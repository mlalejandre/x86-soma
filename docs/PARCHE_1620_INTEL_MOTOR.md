# Parche 1620: primer contacto con los motores de la gráfica

<!-- SOMA_1620_INTEL_MOTOR -->

Va encima del 1619. Es la puerta de la fase G de [GRAFICA_PLAN.md](GRAFICA_PLAN.md).

## Qué es

Hasta ahora SOMA solo le decía a la gráfica qué memoria enseñar. Los motores son procesadores aparte que leen órdenes y pintan solos. El filtro CRT, Modelado 3D y WebGL dependen de una pregunta que solo contesta el equipo de verdad: si se les manda una orden como dice el manual, ¿la cumplen?

`pantalla motor` lo pregunta. No pinta nada en la pantalla ni toca el panel:

1. Despierta cada motor y lo reinicia.
2. Le da una memoria propia, un contexto y unas pocas órdenes.
3. El motor de copias tiene que pintar un cuadrado de 64x64 en memoria. Los dos tienen que escribir un sello al acabar.
4. SOMA mira el cuadrado punto a punto y los reinicia otra vez, para que no quede nada en marcha.

`escritorio banco intel` ([1619](PARCHE_1619_BANCO_INTEL.md)) lo hace también, al final y con el informe ya guardado.

## Qué se espera

**Puede que no salga a la primera.** Es la parte que menos se puede comprobar sin el equipo. Si un motor no contesta, la orden lo deja en una décima de segundo, lo reinicia y apunta seis registros suyos. Con ellos se sabe en qué orden se paró.

La memoria que usa (132 KB) no se devuelve hasta reiniciar: si el motor se quedara a medias, podría escribir en ella.

## Qué viene después, si contesta

Un triángulo, el filtro CRT, Modelado 3D y, al final, WebGL. Cada paso necesita ver el resultado del anterior en el portátil, así que no se adelanta código a ciegas.

## Pruebas

`tests/test_intel_motor_1620.c`. La gráfica simulada **interpreta** lo que se le manda: sigue el descriptor, el contexto, la tabla de páginas y las órdenes una a una. Detecta un registro mal puesto, una dirección mala o una orden mal formada.
