# Parche 687 — `date +FORMATO`, `history N`, `ls -S` y `tree` con colores

<!-- SOMA_687_UNIX2 -->

Otra ronda de usuario experto. Ya iban: `cd ~/Documentos`, `wc -l *.txt`, `find . -name '*.txt' | wc -l`,
`cat a b > c`, `cd ../..`, `cd`, `du -h`. Arreglado:

| Escribió | Antes | Ahora |
|---|---|---|
| `date +%F` | «uso: hora \| hora zona …» (error) | `2026-12-10` |
| `date +%A %e de %B, %H:%M` | se lo pasaba a SOMA (el «de» parecía una frase) | `jueves 10 de diciembre, 01:18` |
| `history 3` | las 64 últimas | las 3 últimas |
| `ls -S` | sin ordenar | de mayor a menor tamaño (`listar -S` también) |
| `tree ..` | sin colores | con los colores de `ls` (685) |

- `tc_fecha` (`terminal_core.c`, pura): %Y %y %m %d %e %H %M %S %j %A %a %B %b %F %T %D %% (días y meses en español; %D es
  dd/mm/aa). `hora +FORMATO` la usa (`hora.c`), y `date` es `hora` en SOMA (668). `ar_frase_tras_orden` ya no toma por frase
  una orden cuyo primer argumento empieza por `+`, `-`, `$` o `%`.
- `ls -t` (por fecha) no se puede: Mi unidad no guarda la fecha de cada archivo en la lista.

Pruebas: `tests/test_terminal_687.c` y `tests/test_arch_lista_646.c`.
