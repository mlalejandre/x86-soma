# Parche 657 — Alias guardados y `cd` que recuerda adónde vas

<!-- SOMA_657_ALIAS -->

## Alias

```
alias docs = cd ~/Documentos        (o sin el =: alias docs cd ~/Documentos)
docs                                -> cd ~/Documentos
alias ll listar -r                  ll Proyectos  ->  listar -r Proyectos
alias                               los lista
alias -q docs                       lo quita
```

Se guardan en `/etc/terminal_alias.txt` (para siempre, en todas las terminales). Un alias no puede llamarse como una orden de
SOMA. Se expanden en `dispatch_command_usuario` (solo la primera palabra, una vez: un alias no llama a otro) y salen en verde en
la línea como las órdenes (654).

## `cd` (y `ir`) con memoria

Cada carpeta a la que se entra con `cd` se apunta (`/etc/terminal_carpetas.txt`, las 100 más visitadas). Si `cd <algo>` no
encuentra la carpeta por su ruta ni por su nombre, va a **la más visitada cuyo nombre contiene ese trozo**: tras entrar una vez en
`Proyectos/web`, `cd we` lleva allí desde cualquier sitio. `ir` es lo mismo que `cd`, por si sale más natural (`ir clase`).

`tc_alias_*` y `tc_frec_*` (`terminal_core.c`, `tests/test_terminal_657.c`) son puras; `cmd_alias`, `frec_anota` y
`frec_busca` están en `shell_listar.c`.
