# Parche 1440: sugerencias y ayuda al escribir

<!-- SOMA_1440_NEOGEO_SUGIERE -->

Va encima del 1439. Para usar una función del motor había que saber que existía, abrir su archivo y mirar qué lleva dentro. Ahora sale al escribir.

## Qué hay

- **La lista**: a partir de dos letras, o detrás de un punto. Primero lo de dentro de la función, luego lo del juego y lo del motor. Con tres letras encuentra también por
  el medio del nombre. Solo salen las cosas de los archivos que el programa importa, y las del motor que empiezan por `_` no salen hasta que se escribe el `_`.
- **Lo que va dentro**: en los paréntesis de una función del motor, tuya, del lenguaje o de una estructura.
- **Qué es**, en el botón derecho.

No sale en los comentarios, ni en los textos entre comillas, ni al poner nombre a algo nuevo. Intro sigue siendo Intro mientras no se elija con las flechas.

Está explicado en `docs/NEOGEO_ESTUDIO.md`.

## En el motor

Las funciones públicas que no decían lo que hacen llevan ahora un comentario. El programa que sale es el mismo.

## Pruebas

`tests/test_ng_1440.c`: escribe como una persona y mira la lista, Tab, Intro, Esc, el ratón, los campos, lo de dentro de los paréntesis, dónde no tiene que salir, y que todas
las funciones públicas del motor estén explicadas.
