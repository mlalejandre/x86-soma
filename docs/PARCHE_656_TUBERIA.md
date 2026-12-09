# Parche 656 — Tuberías en lenguaje natural: `orden | lo que quieras`

<!-- SOMA_656_TUBERIA -->

Detrás de una `|` ya no tiene que ir una orden: puede ir lo que se le pediría a una persona sobre lo que ha salido.

```
cat acta_reunion.txt | traduce al inglés
dmesg | ¿hay algún error?
listar Documentos | ¿cuál es el más grande?
ps | qué programa gasta más memoria
cat balance.csv | suma la columna de gastos
```

- Si lo que va detrás de la **última** `|` no empieza por una orden, la izquierda se ejecuta como siempre y su salida va al
  modelo con la petición (solo puede usar ese texto). La respuesta sale en la Terminal, en texto plano.
- Va en segundo plano (la Terminal sigue disponible y la línea de estado del 649 cuenta los segundos); con una orden detrás
  (`ls | sort`), la tubería de siempre.
- Las salidas muy largas se le pasan por el final (los últimos 12000 caracteres).

`tc_tuberia_ia` (`terminal_core.c`, en `tests/test_terminal_654.c`) decide; `shell_tuberia_ia_hace` (`shell.c`) pregunta.
De paso: `cat` con varios archivos que no existen escribía los errores pegados; ahora uno por línea, con el nombre.
