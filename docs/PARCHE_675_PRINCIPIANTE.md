# Parche 675 — Lo que tropezaba un principiante

<!-- SOMA_675_PRINCIPIANTE -->

Ronda de pruebas haciendo de usuario sin experiencia:

| Escribió | Antes | Ahora |
|---|---|---|
| «cuánto ocupa Documentos» (y `du Documentos`) | «Total: 0 archivos, 0 bytes» (miraba el disco de memoria del sistema) | `listar /usuario/Documentos -r -c`: 9 archivos y 1 carpeta (438 B) |
| `copia acta_reunion.txt a Fotos` | «Uso: copia hacer \| lista \| restaura...» (las copias de seguridad) | `cp acta_reunion.txt Fotos/` (y lo dice: «copiar archivos es cp en SOMA») |
| `Documentos` (solo el nombre de una carpeta) | «¿Querías decir documento?» | entra: «(es una carpeta: entro con cd Documentos)» |
| `mueve acta.txt a la carpeta Documentos` estando en Fotos | **renombraba** el archivo a «Documentos» dentro de Fotos | lo mueve a /usuario/Documentos |
| `mueve agenda.md a Cosas` (no existe) | renombraba | «no existe la carpeta Cosas (créala con: mkdir Cosas)» |

- `tc_sinonimo`: «copia/copiar/mueve/mover X a|en|al [la carpeta] Y» con un nombre de archivo (con punto o barra) es `cp`/`mv`
  a la carpeta Y (con barra al final). Sin nombre de archivo sigue siendo una frase para SOMA («copia la receta de la paella a
  Proyectos», 646); `copia hacer|lista|restaura|estado` sigue siendo la orden de las copias.
- Una ruta con barra al final es una carpeta (`tc_reescribe` ya no la quita). `cp`/`mv` (`arch_destino_carpeta`): si aquí no hay
  ninguna carpeta con ese nombre, la de Mi unidad; si tampoco, se dice en vez de renombrar.
- `du` en Mi unidad = `listar -r -c` (también cuando lo pide el LCM).
- Escribir solo el nombre de una carpeta de la carpeta actual entra en ella (como el «autocd» de zsh); si es una orden, gana la
  orden.

Pruebas: `tests/test_terminal_675.c` (y los cambios esperados en `test_terminal_647.c` y `test_terminal_668.c`).
