# Parche 701 — Juegoteca (6): las órdenes, la búsqueda y lo que falta en archivos protegidos

<!-- SOMA_701_JUEGOTECA_ORDENES -->

## Órdenes nuevas (`megadrive` o `consolas`)

| Orden | Qué hace |
|---|---|
| `megadrive juegoteca [md\|sms\|gg\|nes\|snes\|a26\|ng\|favoritos\|recientes\|tengo]` | la lista de la Juegoteca: título, consola, año, si la tienes, tu nota, el estado y el tiempo jugado |
| `megadrive busca <texto>` | busca en títulos, estudios, editoras, géneros y otros nombres (`busca rockman 2` da *Mega Man 2*) |
| `megadrive nota <juego> <1-10\|quita>` | tu nota |
| `megadrive favorito <juego>` | marca o desmarca el favorito |
| `megadrive estado <juego> pendiente\|jugando\|terminado\|completado\|abandonado\|nada` | el estado |
| `megadrive apunta <juego>: <texto>` | añade una línea a tus notas |
| `megadrive <título>` | si tienes la ROM la abre, y si no te remite a su ficha |

- El juego se escribe como se quiera: sin acentos, sin mayúsculas, con su nombre japonés o europeo. Si hay uno igual en
  varias consolas, se elige con un prefijo: `megadrive favorito gg: sonic the hedgehog`.
- Lo que se cambia desde la terminal se ve al momento en la ventana y se guarda en `/etc/juegoteca.txt`.
- El buscador de la ventana busca también en las editoras y en los otros nombres.
- En el panel de aplicaciones, Consolas sale también al buscar *juegoteca*, *atari*, *neo geo*, *retro* o *carátulas*.

## Pruebas

- `test_mdapp_372` (108): cada orden, sus errores (nota fuera de rango, juego que no existe), el prefijo de consola, las notas
  que se acumulan y que todo queda en `/etc/juegoteca.txt`.
- `make consolas-check` (`prueba_consolas_577.py`, 68): en QEMU, además de jugar las siete consolas, `megadrive juegoteca a26`
  (con la ROM de QEMU como «la tienes»), una nota, una búsqueda por estudio y `megadrive caratulas`.

## Peticiones para archivos protegidos (no se han tocado)

Estos cambios los tiene que aplicar el autor, porque los archivos están en `protected.txt`:

1. **`src/agent/shell.c`**, la ayuda de `megadrive`: menciona solo cinco consolas y no tiene las órdenes de la Juegoteca. Con
   el texto nuevo, el autocompletado de subórdenes (`tc_subordenes`, parche 686) las ofrecería solo:
   ```
   "Consolas (Mega Drive, Master System, Game Gear, NES, Super Nintendo, Atari 2600, Neo Geo): megadrive (juegos encontrados) | megadrive <rom o titulo> | megadrive ventana | megadrive pausa | megadrive guarda [n] | megadrive carga [n] | megadrive para | megadrive imagen <modo> | megadrive consola <interruptor> | megadrive juegoteca [consola] | megadrive busca <texto> | megadrive ficha [juego] | megadrive nota <juego> <n> | megadrive favorito <juego> | megadrive estado <juego> <estado> | megadrive apunta <juego>: <texto> | megadrive caratulas [descarga]"
   ```
2. **`src/agent/lcm_soma.inc`** (alrededor de la línea 1255), para que el orbe entienda «abre el atari», «abre la neo geo» o
   «abre la juegoteca» igual que «abre la super nintendo»:
   ```c
   if (str_eq_ci(x, "atari") || str_eq_ci(x, "juegoteca") || str_eq_ci(x, "neogeo")) { app = "megadrive"; ++i; continue; }   /* SOMA_701 */
   if (str_eq_ci(x, "neo") && i + 1 < n && str_eq_ci(w[i + 1], "geo")) { app = "megadrive"; i += 2; continue; }
   ```
3. **`src/agent/lcm_ordenes.inc`** (línea 426), añadir a la lista de aplicaciones que se abren: `"juegoteca", "atari", "neo geo"`.
