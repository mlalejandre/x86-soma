# Parche 683 — Editar la línea de órdenes como en bash (y sin romper la ñ)

<!-- SOMA_683_EDICION -->

| Tecla | Antes | Ahora |
|---|---|---|
| ← → y Retroceso en «año», «canción» | iban **byte a byte**: el cursor se quedaba en medio de la ñ y el retroceso dejaba un carácter roto | letra a letra |
| Supr | no hacía nada | borra la letra de delante |
| Ctrl+← / Ctrl+→ | Ctrl+→ abría la búsqueda (Ctrl+F y la flecha derecha llegaban igual) | saltan de palabra en palabra (también la `/` de las rutas) |
| Ctrl+U / Ctrl+K | — | cortan hasta el principio / hasta el final |
| Ctrl+W | — | corta la palabra de detrás |
| Ctrl+L | — | limpia la pantalla (lo escrito se queda) |
| `!$` | — | el último argumento de la orden anterior: `mkdir Viajes` y luego `cd !$` |

Ctrl+A / Ctrl+E (inicio / fin), Ctrl+P / Ctrl+N (historial) y Ctrl+R ya iban (son los mismos códigos que Inicio, Fin y las
flechas). Lo cortado va al portapapeles del sistema: se pega con Ctrl+V, y Ctrl+Y sigue abriendo su historial (como en todo SOMA).

- `tc_edita` y `tc_bang` (`terminal_core.c`): la edición, pura y probada (`tests/test_terminal_683.c`).
- El teclado marca las teclas especiales (flechas, Supr...) con un bit más (`console.c`, mods & 4): así se distinguen Ctrl+F de
  Ctrl+→ y Ctrl+D (otra Terminal al lado, 673) de Ctrl+Supr.
- `help` lo cuenta.
