# Parche 668 — Habla como quieras: las órdenes de otros sistemas y en castellano

<!-- SOMA_668_SINONIMOS -->

Salido del *role play* con tres personas (novata, con algo de experiencia y experta): cada una escribía lo que conocía y la
Terminal contestaba «no existe la orden», proponía cosas absurdas («borrar» → «¿cerrar?», «exit» → «edit» con Intro) o se lo
pasaba al modelo para algo tan simple como «¿dónde estoy?».

Ahora lo traduce a la orden de SOMA **y lo dice, atenuado, para que se aprenda**:

```
soma ~> dir
(dir (de Windows) es ls en SOMA)
soma ~/Documentos> borrar carta_banco.txt
(borrar es rm en SOMA)
En la Papelera: carta_banco.txt   (deshaz la devuelve; rm -f borra sin Papelera)
```

| Se escribe | Es |
|---|---|
| `dir`, `ll`, `la` · `type`, `more`, `less`, `ver`/`leer` + texto | `ls` · `cat` |
| `copy`/`copiar` · `move`/`mover` · `ren`/`renombrar` · `del`/`erase`/`borrar`/`eliminar` | `cp` · `mv` · `mv` · `rm` |
| `md` · `rd` · `chdir` | `mkdir` · `rmdir` · `cd` |
| `abre`/`open`/`start`/`xdg-open`, `ver foto.jpg` | `abrir` (nueva: como el doble clic del 661) |
| `top`/`htop` · `free` · `tasklist` · `ipconfig`/`ifconfig` · `date`/`fecha` | `monitor` · `ram` · `ps` · `red` · `hora` |
| `man`, `info`, `which`, `whatis` | `help` |
| `sudo X`, `doas X` | `X` («en SOMA no hace falta sudo») |
| «¿dónde estoy?» · «¿qué puedo hacer?» · «atrás» / «volver» · «inicio» · «¿qué hay aquí?» | `pwd` · `help` · `cd ..` · `cd` · `ls` |
| `cls`, «limpiar pantalla» · `exit`, `salir`, `quit` · `!!`, «repite» | limpia · **cierra la Terminal** · repite la anterior |

Con artículos o preposiciones («borra la carta del banco», «copia la receta a Proyectos») sigue siendo una frase para SOMA.
Las erratas ya no proponen órdenes que se parecen poco (palabras de hasta 6 letras: solo a una letra de distancia). Y la ayuda
contesta «¿cómo veo mis fotos?» sin modelo (`abrir Imagenes`).

`tc_sinonimo` (`terminal_core.c`, `tests/test_terminal_668.c`); `abrir` (`shell_listar.c`) y `gui_abre_archivo`
(`gui_ventanas.c`); se aplica en el Intro de la Terminal (`gui.c`).
