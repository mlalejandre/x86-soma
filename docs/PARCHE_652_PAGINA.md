# Parche 652 — Salidas largas paginadas y un `help` que se entiende

<!-- SOMA_652_PAGINA -->

## Paginación

Cuando lo que escribe una orden (o SOMA) no cabe en la ventana, la vista ya no salta al final: se queda con la orden arriba,
como `less`, y una barra abajo dice cuánto falta:

```
 -- más (quedan 228 líneas) --   Espacio: otra página    Intro o q: al final
```

**Espacio** o AvPag avanzan una página; **Intro**, **q** o **Esc** van al final; escribir cualquier otra cosa también (y lo
escrito va a la línea). La rueda y la barra de desplazamiento siguen funcionando igual. `tc_rows_since` y `tc_scroll_para`
(`term_core.c`, con su prueba en `test_termcore.c`) calculan dónde empieza la salida; `term_ui.c` decide al dibujar.

De paso: `help all` salía cortado (la ayuda se escribía en 12 KiB y la Terminal se quedaba con 4 KiB aunque hubiera capturado
todo). Ahora la ayuda tiene 32 KiB y, si el búfer de la orden se llena, la Terminal enseña lo capturado, entero.

## `help`

- `help` a secas es una primera página corta, por tareas: lo más usado (archivos, escribir, internet, sistema, SOMA), cómo
  preguntar (`? cómo comprimo una carpeta`), `help <orden>`, `help <tema>` con la lista de temas y `help all`.
- Las 142 órdenes que caían en «Otros (sin categoría)» tienen tema: Ayuda y sistema, Archivos y texto, Discos y copias,
  Aplicaciones, IA y multiagente, Programación, Red y web, Hardware y portátil, Memoria y diagnóstico, Procesos, Interfaz
  gráfica, Depuración y energía.
- Si una palabra es a la vez orden y tema (`help archivos`, `help red`, `help memoria`), salen las dos cosas.
