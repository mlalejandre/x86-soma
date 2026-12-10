# Parche 688 — `sort` completo: `-u`, `-f`, `-k N`, `-t SEP`

<!-- SOMA_688_SORT -->

`sort` solo entendía `-r` y `-n`. Ahora también:

- `-u` sin repetidos (`cat a b | sort -u`);
- `-f` sin distinguir mayúsculas;
- `-k N` por la columna N (hasta el final de la línea, como en Unix);
- `-t SEP` el separador de columnas (`-t ,` o `-t,`; sin él, los espacios).

Juntas o separadas: `sort -rn -t , -k 2 balance.csv` ordena el balance por ingresos, de mayor a menor.

- `tc_sort_compara` (`terminal_core.c`, pura): la columna, numérica o no, sin mayúsculas. Pruebas: `tests/test_terminal_688.c`.
- La carpeta actual: `sort` ya no toma el `,` de `-t ,` ni el `2` de `-k 2` por archivos (`tc_reescribe`, como `cut`, 677).
