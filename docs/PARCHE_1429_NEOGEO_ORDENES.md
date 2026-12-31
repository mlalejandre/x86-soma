# Parche 1429: el depurador, desde la Terminal

<!-- SOMA_1429_NEOGEO_ORDENES -->

Va encima del 1428. El depurador del estudio (1419 y 1426) se maneja también con órdenes, con el estudio abierto y a la vista:

```
megadrive neogeo depura                              dónde está parado, la instrucción y los registros
megadrive neogeo depura juega
megadrive neogeo depura para codigo/principal.ns:12  pararse ahí; otra vez, dejar de hacerlo
megadrive neogeo depura paso [entra|sale|instruccion]
megadrive neogeo depura sigue
megadrive neogeo depura vigila [variable]            pararse cuando cambie; sin nombre, dejar de hacerlo
megadrive neogeo depura lee cuadros
```

La orden la hace la ventana en su turno; la Terminal espera la respuesta tres segundos como mucho. `lee` y `vigila` valen para variables sueltas, no
para tablas ni para lo de dentro de una estructura: eso, en «Por dentro».

## Lo que faltaba por comprobar del 1426

El paso a paso solo estaba probado sin el proceso del emulador por medio. Con estas órdenes se prueba en SOMA arrancado en QEMU, con el emulador en su
proceso aparte (ring 3): `tests/prueba_neogeo_pasos_1429.py`. Se para en una línea del motor, entra en una función, sale, avanza una línea y tres
instrucciones, sigue hasta la parada siguiente dentro del mismo cuadro y se para al cambiar una variable. Todo salió bien, sin tocar nada del 1426.

## Pruebas

- `tests/test_ng_1429.c`: las órdenes, lo que contestan y lo que dicen cuando algo no va.
- `tests/prueba_neogeo_pasos_1429.py`: lo de arriba, en QEMU.

## Sin verificar

No está probado en el equipo real.
