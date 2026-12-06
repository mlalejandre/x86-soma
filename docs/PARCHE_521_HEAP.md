# Parche 521 — `heap` ya no se queda memoria, y el terminal dice la versión de verdad

<!-- SOMA_521_HEAP -->

Punto 4 del plan de la caza de fallos, y un detalle visto en la misma sesión.

- **`heap` solo informa.** Cada `heap` ejecutaba también la autoprueba del asignador, que hace crecer el montículo tanto como lo
  que tiene libre para comprobar que crece, y esa memoria ya no vuelve: con aplicaciones abiertas, 30–60 MB más **cada vez**
  (medido: 73 → 104 → 164 MB proyectados en tres `heap` seguidos). Ahora la autoprueba solo corre con `heap prueba`, y avisa de que
  esa memoria se queda reservada hasta reiniciar. (La autoprueba está en `mem.c`, que es un archivo protegido: no se toca.)
  También deja de inflar las medidas de `tools/soak_check.py`, que lee la memoria usada de la salida de `heap`.
- **El terminal decía «SOMA v0.2»** (y «x86_64» también en AArch64). Ahora pone «SOMA 0.3 pre-beta» y la arquitectura real.
  (El mismo texto viejo está en `shell.c` y en el panel web de `httpd.c`, que son archivos protegidos.)
- Descartado del plan: `free` no imprime dos veces en el terminal; solo salía duplicado en el registro de las órdenes automáticas
  de QEMU (la consola más la respuesta).

## Pruebas

| Prueba | Resultado |
|---|---|
| En QEMU: `heap`, `free`, `heap`, `free`: el montículo se queda en 14,49 MiB proyectados; `heap prueba` hace la autoprueba (superada) | bien |
| En QEMU: el terminal abre con «SOMA 0.3 pre-beta» | bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades, fuentes, letra): 25 bien, ninguna falla |
