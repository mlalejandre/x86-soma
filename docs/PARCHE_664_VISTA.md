# Parche 664 — `cat` de un CSV, como tabla; de un Markdown, con formato

<!-- SOMA_664_VISTA -->

```
soma ~/Documentos> cat balance.csv
mes      ingresos  gastos
-------------------------
enero    1200      900
febrero  1350      1000
```

- **CSV** (con `,`, `;` o tabulador): columnas alineadas, la cabecera en negrita con una raya debajo; las celdas de más de 24
  caracteres se cortan con `...` (el archivo no cambia).
- **Markdown** (`.md`): títulos en cian, `**negrita**` en ámbar, `` `código` `` en verde, listas con `-`, bloques de código sangrados.
- Solo para la persona en la Terminal: para los agentes y en una tubería (`cat balance.csv | resume`), `cat` da el texto tal
  cual.

`tc_csv_tabla` y `tc_md_terminal` (`terminal_core.c`, `tests/test_terminal_664.c`); se usan en `cmd_cat`
(`shell_archivos.c`).
