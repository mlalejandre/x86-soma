# Parche 1409: NeoScript, el lenguaje de los juegos de Neo Geo

<!-- SOMA_1409_NEOSCRIPT -->

Va encima del 1408. Un proyecto puede tener su código en NeoScript: se escribe como Python y se compila a instrucciones del 68000. La guía está en
`docs/NEOSCRIPT.md`. Se usa poniendo un archivo `.ns` en `codigo:`, en `proyecto.txt`; las plantillas que ya vienen así son del parche 1410.

## Cómo está hecho

- `src/apps/neo_ns.c` lee el programa, `neo_ns_tipos.inc` le pone los tipos y calcula lo que es fijo, y `neo_ns_gen.inc` saca el ensamblador,
  que monta `neo_ens.c`.
- Las variables viven en registros. Los registros se reparten según lo que se usa cada una y mientras hace falta.
- `tabla[i]` dentro de un `for` avanza con un puntero, sin multiplicar en cada vuelta.
- Al final hay un repaso que quita lo que sobra y junta lo que se puede juntar.
- Corre en el proceso aislado, con 64 KB de pila. Lo que se anida lleva tope; con el peor programa que hemos encontrado usa 51 KB.

El ensamblador entiende una directiva nueva, `linea "archivo", n`: así sus errores señalan la línea del `.ns`.

## Lo que cuesta

Frente a la misma rutina escrita a mano, en ciclos:

| Rutina | Coste |
| --- | --- |
| Mover 32 objetos | 104 % |
| Buscar choques | 104 % |
| Montar la lista de sprites | 112 % |
| Volcar una tabla al vídeo | 136 % |
| Descomprimir | 138 % |
| Sumar una tabla | 116 % |

La media es del 118 %, y el objetivo era no pasar del 130 %.

## Pruebas

- `tests/test_ng_1409.c` ejecuta 31 programas en el 68000 de SOMA: uno que pasa por todo el lenguaje y 30 al azar. Lo que tiene que salir se calcula
  aparte, en `tests/asm/ng_1409_hace.py`, con las reglas del lenguaje. Con otras semillas se han probado unos 9.000.
- 63 errores, con su línea y lo que tienen que decir.
- 1.500 fuentes estropeados al azar en cada pasada; aparte, 200.000 más, sin que se rompa nada.
