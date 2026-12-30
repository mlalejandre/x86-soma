# Parche 1406: los cartuchos de Neo Geo con chips propios

<!-- SOMA_1406_NEOGEO_CHIPS -->

Va encima del 1405. Algunos cartuchos llevan un chip que el juego consulta mientras funciona. Sin él, el juego se cuelga, se queda en negro o
hace cosas raras.

## Qué chips hay ahora

| Chip | Juegos | Qué hace |
|---|---|---|
| NEO-SMA | KOF 99, Garou, Metal Slug 3, KOF 2000 | Bancos barajados y un generador de números |
| NEO-PVC | Metal Slug 5, SVC Chaos, KOF 2003 | RAM, conversor de colores y banco en cualquier sitio |
| NEO-CMC (capa fija) | De KOF 99 en adelante | Letras de 512 KB, con banco por fila o por casilla |
| Protección de Metal Slug X | Metal Slug X | Da la ROM bit a bit |
| Protección de KOF 98 | KOF 98 | Tapa la cabecera del cartucho |
| PRO-CT0 | Fatal Fury 2 | El juego comprueba que está |
| RAM en el cartucho | Jockey Grand Prix | 8 KB |

El juego se reconoce por su número (`$108` de la ROM P). Las versiones de 5 MB de los mismos juegos, sin chip, siguen con bancos corrientes.

## Garou y Metal Slug 3: dos cartuchos

Salieron con dos versiones del NEO-SMA que no se distinguen por el número del juego. SOMA usa la primera. Si el juego no arranca:

```
megadrive neogeo cartucho 2
```

Se guarda, y cuenta al volver a abrir el juego. `megadrive neogeo cartucho 1` vuelve a la primera.

## Lo que hay que saber

- La ROM tiene que venir **descifrada**, como en los `.neo`. SOMA no descifra los `.zip` de estos juegos y lo dice al abrirlos (1405).
- KOF 98 cifrado (`242-p1.p1` de MAME) tampoco se descifra: en `.zip` no arranca.
- Las partidas guardadas de antes siguen valiendo en los juegos sin chip.

## Sin comprobar

No se ha probado con ninguno de estos juegos. Los chips se han hecho con la documentación de wiki.neogeodev.org y de MAME (de ahí, solo los
datos: direcciones, tablas y orden de los bits, con su crédito en `src/apps/ng_chip.inc`). La wiki describe un generador de números en Metal
Slug 3 que MAME tiene desactivado; se ha seguido a MAME.

## Pruebas

`tests/test_ng_1406.c`, con cartuchos inventados: los bancos de los seis NEO-SMA, el generador, el conversor de colores del PVC de ida y
vuelta, los seis valores que Fatal Fury 2 espera, los dos tipos de capa fija y las partidas guardadas (también estropeadas).
