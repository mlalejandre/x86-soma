# Parche 669 — Para quien viene de Linux: lo de siempre funciona

<!-- SOMA_669_UNIX -->

Del *role play* con una persona que usa la terminal a diario en Linux: casi nada de lo que escribía por costumbre hacía lo
esperado (`ls | sort` listaba archivos del sistema, `cd X && ls` listaba otra carpeta, `grep -r` buscaba en el sistema,
`find -name` no encontraba nada, `wc -l` no leía de la tubería, `mkdir -p`, `cp -r` y `mv *.md` fallaban y `du -sh .` decía 0).

| Ahora | Cómo |
|---|---|
| `cd ~/Documentos && ls ; cat nota.txt` | paso a paso, cada uno con la carpeta del momento; si algo falla, lo de detrás de `&&` no se hace (y se dice) |
| `ls \| sort -r`, `ls \| grep a`, `cat x \| wc -l` | cada parte de la tubería con la carpeta actual; `ls` en una tubería da un nombre por línea; `wc -l/-w/-c` |
| `grep -r paella .` | `contiene paella .` (busca dentro de los archivos de esa carpeta) |
| `find . -name "*.txt" -type f` | `listar . *.txt -r -f` |
| `du -sh .` | `listar . -r -c` (cuántos y cuánto ocupan) |
| `mkdir -p Viajes/2026` | crea también las carpetas de en medio |
| `cp -r clase clase_copia`, `cp nota.txt Proyectos/` | copia carpetas enteras en Mi unidad; a una carpeta, dentro con su nombre |
| `mv *.md ../Proyectos/`, `rm *.tmp`, `cp a*.csv Copias/` | comodines en Mi unidad (`rm` sigue mandando a la Papelera) |
| `rm -r X`, `rm -rf X`, `ls -la`, `head -3` | se entienden (`rm -r` = `rm`, `-rf` = `-f`; `head -n 3`) |
| `cat x \| grep y` | sin números de línea delante (como en Unix) |

`tc_unix` y `tc_secuencia` (`terminal_core.c`, `tests/test_terminal_669.c`) son puras; las secuencias y tuberías se arman en
`dispatch_command_usuario` (`shell.c`); comodines y `cp -r` en `shell_archivos.c`; `mkdir -p` en `shell_utilidades.c`.
