# Parche 677 — Lo que echaba de menos un usuario experto

<!-- SOMA_677_EXPERTO -->

Ronda de pruebas haciendo de usuario que viene de Linux/macOS. Ya iban bien: `ls | wc -l`, `cat x | sort -r | head -2`,
`cd -`, `which ls`, `date`, `pwd; cd ..; pwd`, `ps`. Faltaba:

| Escribió | Antes | Ahora |
|---|---|---|
| `cut -d, -f1,3 balance.csv` | se lo pasaba a SOMA (al modelo) | las columnas 1 y 3 |
| `sed 's/Ana/ANA/' acta.txt` | al modelo | cambiado (`g`, `&`, `3d`, `/x/d`) |
| `awk '{print $1}' agenda.md` | «No existe la orden awk» | el primer campo; también `-F,`, `$NF`, `NR`, `'/x/ {print $2}'`, `"texto"` |
| `cat agenda.md \| tr a-z A-Z` | al modelo (y sin modelo, error) | en mayúsculas; `tr -d '0-9'` quita |
| `seq 3` | al modelo | 1 2 3 (`seq 2 8`, `seq 0 5 50`) |
| `grep -c a acta.txt` | «archivo no encontrado» | 3 |
| `grep -vi ana acta.txt` | — | las que no la tienen (las opciones van juntas o separadas) |
| `uniq --help` | «uniq: no encontrado: --help» | la ayuda de uniq (cualquier orden: `--help` o `-?`) |
| `alias ll='ls -la'` y luego `ll` | ganaba el sinónimo de SOMA (`ll` = `ls`) | gana tu alias |

- La lógica es pura y está probada (`tc_cut`, `tc_sed`, `tc_awk`, `tc_tr`, `tc_seq` en `terminal_core.c`); las órdenes
  (`shell_utilidades.c`) solo leen el archivo o la tubería y escriben el resultado. Todas admiten tuberías
  (`seq 1 3 | awk '{print "n=" $1}'`).
- awk es el sencillo: imprimir campos, con filtro. Lo demás (variables, `END`, `+=`) dice qué entiende.
- Las rutas con la carpeta actual: `sed` y `awk` el último argumento; `cut` el último que no es el valor de `-d`/`-f`/`-c`
  (`tc_reescribe`, tipo `C`).
- `help` los lista en «Archivos y texto».

Pruebas: `tests/test_terminal_677.c`.
