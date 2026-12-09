# Parche 671 — SOMA pregunta antes de hacer lo que no se puede deshacer

<!-- SOMA_671_CONFIRMA -->

Cuando en la Terminal se le pide algo a SOMA con una frase, lo que **no tiene vuelta atrás** no lo ejecuta: lo propone y pregunta.

```
soma ~> elimina mi nota.txt para siempre
Lo borro para siempre (no irá a la Papelera).
SOMA quiere hacer: rm -f "/usuario/mi nota.txt"
  (lo borra para siempre, sin pasar por la Papelera)
¿Lo hago? (s/n) vale
> rm -f "/usuario/mi nota.txt"
Archivo eliminado.
```

- **Qué se pregunta** (`tc_peligrosa`, `terminal_core.c`): `rm`, `rmdir`, vaciar la Papelera, formatear o borrar particiones,
  escribir sectores, restaurar copias, `rollback`, apagar/reiniciar, `kill`, enviar un correo; y `write` **solo** si el archivo ya
  existe (lo sobrescribiría). Borrar a secas sigue yendo a la Papelera sin preguntar (se deshace con `deshaz`, 653).
- **La respuesta** (`tc_respuesta_si`): s, sí, vale, ok, hazlo, adelante... = sí; n, no, cancela, mejor no... = no. Otra orden
  cualquiera cancela lo propuesto y se ejecuta. La orden confirmada entra en el historial.
- **Cómo**: mientras dura una misión de la Terminal (`shell_confirma_on`), `dispatch_agent_command` no ejecuta lo peligroso:
  lo guarda (`shell_confirma_propone`) y le dice al modelo que está pendiente. Al acabar, `gui_agente.c` lo enseña y pone el
  prompt «¿Lo hago? (s/n)»; `gui.c` recoge la respuesta. Desde el panel de SOMA (sin Terminal) todo sigue como antes.

Arreglos de la ronda de pruebas como usuario:
- «borra X **para siempre** / definitivamente / del todo»: antes buscaba un archivo llamado «para siempre el archivo X»
  (`agent_ruta.c`) o lo mandaba a la Papelera como `borra` = `rm` (668); ahora es una frase y se propone `rm -f`.
- `write "mi nota.txt" "hola"`: el nombre con comillas y espacios se escribía mal (y se tomaba por una frase).
- `rm -f "ruta con espacios"`: las comillas llegaban al disco.
- «elimina mi nota.txt»: el «mi» se quitaba como un artículo; si el nombre exacto existe, se encuentra (`al_busca`).

Pruebas: `tests/test_terminal_669.c` (tc_peligrosa, tc_respuesta_si, sinónimos) y `tests/test_arch_lista_646.c`.
