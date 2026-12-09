# Parche 663 — La siguiente orden, sugerida

<!-- SOMA_663_SIGUIENTE -->

Tras algunas órdenes, la Terminal deja atenuada en la línea la que casi siempre viene después (Tab la escribe; escribir otra
cosa la quita):

| Tras | Sugiere |
|---|---|
| `extraer fotos.zip` (Hecho: /usuario/fotos) | `cd ~/fotos` |
| `cd Documentos` | `ls` |
| `mkdir Viajes` | `cd Viajes` |
| `write nota.txt ...` | `cat nota.txt` |
| `descargar ...`, `comprimir ...` | `ls` |

Solo si la orden ha ido bien. Sin modelo: `tc_siguiente` (`terminal_core.c`, en `tests/test_terminal_658.c`); se pone en
primer plano (`gui.c`) y en segundo plano (`tbg_show`, `gui_agente.c`).
