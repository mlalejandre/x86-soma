# Parche 914 — megadrive medir ya no marca tirones que no se ven

<!-- SOMA_914_MEDIR_VISTOS -->

Quinto de la lista de mejoras (el cuarto, las paradas del escritorio mientras se juega, espera a una medida tuya en el T480s).

## El problema

La línea «entre cuadros que llegan a la ventana (lo que se ve)» de `megadrive medir` apunta la hora a la que el escritorio
(`md_app_tick`) recoge un cuadro nuevo del juego, y cuenta como «tirón» cada hueco de más de 25 ms. Desde el 796 y el 905 el
escritorio **espera al retrazado** antes de enseñar el cuadro: lo recoge en un momento de su vuelta que no es el momento en que
el panel lo enseña. Con eso, la línea marcaba cientos de tirones por minuto que no se veían, mientras la línea de los retrazados
(«cuadros nuevos del juego en pantalla: ... a un retrazado cada uno (bien) ...»), que sí mide lo que se ve, decía que iba bien.
Confundía.

## Qué cambia

- **Con el barrido leído** (gráfica Intel, como el T480s): la línea pasa a llamarse **«entre cuadros que recoge el escritorio»**,
  da la mediana, el p95 y el peor hueco, **no cuenta tirones**, y dice que lo que se ve está en la línea de los retrazados.
- **Sin barrido** (QEMU, otras gráficas): la línea sigue igual, porque es la mejor medida que hay
  (`tests/prueba_consolas_577.py` la sigue buscando).

## Pruebas

`tests/test_emu_medida_759.c`: con un barrido simulado, la línea nueva sale, no cuenta tirones, no aparece la antigua y la de los
retrazados sigue; sin barrido, la de siempre.
