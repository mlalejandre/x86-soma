# Parche 809: quién tuvo la pantalla mientras el escritorio esperaba

Marcador: `SOMA_809_TURNO_QUIEN`. Va con el 806, para encontrar las paradas de 9 y 11 segundos medidas en el ThinkPad.

## Por qué

Cuando otro hilo necesita dibujar, pide el turno de pantalla y el escritorio se para en un punto seguro hasta que se lo devuelve:

- el agente, con `gui_enter`, para abrir ventanas, escribir un archivo «en vivo» o ejecutar un programa gráfico (PARCHE 091);
- cualquier hilo, con `gui_turn_begin`: los documentos que se pintan fuera de pantalla, la Hoja de cálculo y alguna orden (SOMA_248).

Mientras tanto el escritorio no responde al ratón, y esa espera no tiene tope. Si quien tiene el turno hace algo lento con él
cogido, el escritorio se queda congelado. El 806 dice si una vuelta larga se fue «esperando al agente» o «esperando a otro hilo que
dibuja», pero no quién ni desde dónde. Hay unos 40 sitios que piden turno.

## Lo que hace

Cada turno se mide desde que el escritorio lo cede hasta que se devuelve. Del más largo se guarda:

- cuánto duró;
- el hilo (su nombre: `soma_agente`, `cmds`…);
- la dirección desde la que se pidió;
- si era el agente, el principio de su misión.

`escritorio latencia` lo dice debajo de la vuelta más larga (y empieza de cero):

```
  turnos de pantalla (el escritorio espera a otro hilo): 1, de 100 ms o mas 0; el mas largo 5 ms, del hilo cmds, pedido desde 0x00000000002599D7
```

`make donde DIR=0x00000000002599D7` traduce la dirección a la función (aquí, `cmd_hoja`) con el `soma.elf` de esa misma
compilación. Usa `addr2line` (binutils) o `llvm-addr2line`.

No cambia cómo se piden ni se devuelven los turnos (las pruebas que los imitan siguen igual): solo se apuntan.

## Pruebas

- En QEMU, `make banco-escritorio BANCO_ARGS="--quieto --segundos 5 --antes 'hoja contactos'"`: un turno del hilo `cmds`, y
  `make donde` lo lleva a `cmd_hoja`.
- `tests/test_turno_809.py`: se mide desde que el escritorio cede hasta que se devuelve, en los dos caminos, con el hilo, el sitio y
  la misión.
