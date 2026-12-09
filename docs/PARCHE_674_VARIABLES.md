# Parche 674 — Variables y bucles `for` en la Terminal

<!-- SOMA_674_VARIABLES -->

De la ronda de pruebas como usuario experto: `for`, `export X=1` y `echo $X` no existían, y escribirlos daba sugerencias sin
sentido («¿Querías decir hora, sort o font?»). Ahora:

```
soma ~> X=hola
soma ~> echo $X mundo
hola mundo
soma ~> export DOC=/usuario/Documentos
soma ~> cd $DOC
soma ~/Documentos> for f in *.txt; do wc -l $f; done
> wc -l acta_reunion.txt
3
> wc -l apuntes_historia.txt
1
...
soma ~/Documentos> for n in {1..3}; do echo n=$n; done
```

- **Variables** (`tc_var_asigna`, `tc_var_expande`): `X=valor`, `export X="con espacios"`, `unset X`, `export` las lista;
  `$X` y `${X}` en cualquier orden (no dentro de comillas simples); `$HOME`, `$PWD` y `$USER` de serie. Una variable que no
  existe lo dice («La variable NADA no existe. Se pone con: NADA=valor»), en vez de dejarla vacía sin avisar. Viven mientras
  SOMA está encendido.
- **for** (`tc_for`): `for V in LISTA; do ÓRDENES; done`. La lista puede ser palabras, comodines (`*.txt`, `Documentos/a*`, con
  la carpeta actual: `shell_glob`) o `{1..5}`. Cada vuelta enseña lo que hace (`> wc -l acta.txt`), como las recetas (666).
  Como mucho 100 vueltas. Mal escrito, dice cómo es.
- **Lo que no hay** (`tc_shell_no`): `while`, `until`, `if`, `case`, funciones, `source`, `$(...)` y `` `...` `` dicen qué
  usar en su lugar (for, &&, alias, una tubería o una frase para SOMA).
- La respuesta a «¿Lo hago?» (671) se ve como `¿Lo hago? (s/n) n`, no como `soma ~> n`.
- `help` lo cuenta.

Pruebas: `tests/test_terminal_674.c`.
