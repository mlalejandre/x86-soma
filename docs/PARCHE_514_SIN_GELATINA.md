# Parche 514 · Sin la gelatina al arrastrar

Petición del propietario: «Eliminar definitivamente el efecto gelatina de las ventanas al moverse, no me convence».

## Qué cambia

- Al arrastrar una ventana por su título se mueve **rígida**, como antes del 505: se repinta el escritorio cada 16 ms con la
  ventana en su sitio nuevo, sin deformarse y sin temblar al soltarla.
- Se quita todo su código (`src/ui/gui_gelatina.c` se queda solo con la gota de cerrar) y la orden `escritorio gelatina on|off`.
  Ya no se reservan las dos copias de pantalla que hacía al empezar a arrastrar.
- No cambia nada más: apartar y traer como un fluido (505), la gota al cerrar (510), el ratón libre durante las animaciones (510)
  y `escritorio movimiento off`, que lo quita todo.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, arrastrar Ajustes por el título en pasos pequeños y soltar | la ventana se mueve entera, sin deformarse, y queda bien pintada |
| `grep` de `hz_gel` y `gelatina` en `src` | solo los comentarios que explican que se quitó |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint, correo, partitura): 20 bien, ninguna falla |

Archivos: `src/ui/gui.c`, `src/ui/gui_gelatina.c`, `src/agent/shell_apps.c`, `README.md`, `CLAUDE.md`. Marcas:
`SOMA_514_SIN_GELATINA`.
