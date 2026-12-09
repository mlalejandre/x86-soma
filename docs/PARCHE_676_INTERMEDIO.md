# Parche 676 — Lo que tropezaba un usuario con algo de experiencia

<!-- SOMA_676_INTERMEDIO -->

Ronda de pruebas haciendo de usuario intermedio (ya usa `grep`, tuberías y redirecciones):

| Escribió (en ~/Documentos) | Antes | Ahora |
|---|---|---|
| `grep presupuesto *.txt` | «grep: archivo no encontrado» | busca en cada archivo y enseña solo los que lo tienen, con su nombre |
| `grep zzz *.txt` | — | «grep: sin coincidencias en ninguno de esos archivos.» |
| `head -1 *.md`, `cat *.txt`, `tail`, `wc` con comodines | «no encontrado» | una vez por archivo, diciendo cuál (`> head -1 agenda.md`) |
| `echo hola > saludo.txt` | «Error: solo puedes escribir en /usuario» (no usaba la carpeta actual) | `/usuario/Documentos/saludo.txt` |
| `echo adios >> saludo.txt` | escribía «adios >> saludo.txt» en pantalla | lo añade al final |

- `tc_redir_ruta`: el archivo de `>`/`>>` con la carpeta actual. La redirección (`shell.c`) admite `>>`, rutas largas
  (antes 64 letras, no cabían las de Mi unidad) y termina con salto de línea, como en Unix (`echo a > f; echo b >> f` deja dos
  líneas).
- `tc_glob_secuencia`: `grep`, `cat`, `head`, `tail` y `wc` con un comodín se hacen archivo a archivo (con `shell_glob`, 674).
  Con `grep`, sin hablar (`shell_grep_callado`) y luego solo los que lo tienen.
- Comprobado que ya iban: `cat x | grep Ana`, `ls -l | sort`, `touch`, `ls -la`, `tail -1`, `find . -name '*.md'`,
  `history | tail -3`.

Pruebas: `tests/test_terminal_676.c`.
