# Parche 525 — La rueda corre la página aunque tenga cabecera fija o pegajosa

<!-- SOMA_525_CAPAS -->

Punto 3 del plan de `docs/NAVEGADOR_ANALISIS_523.md`. Toca archivos de `protected.txt` (`websvc.c`, `web_r3.c`, `web_r3_abi.h`) con permiso expreso.

## El fallo

Desde el parche 203 el núcleo enseña el fotograma corrido mientras el motor pinta el siguiente: la rueda responde al momento.
Pero si la página tiene algo con `position: fixed` o `position: sticky` (la cabecera, una barra de cookies, el botón de
«subir»: casi todas las webs de hoy), el fotograma no se podía correr, porque lo fijo se habría movido con la página. Cada paso
de rueda tenía que esperar a que el motor repintara la vista entera: unos 290 ms por paso en QEMU.

## El arreglo: dos capas

- `src/user/websvc.c`: con fijos o pegajosos el motor pinta el fotograma en dos capas dentro de la misma superficie:
  - el **fondo**, el doble de alto que la vista como cualquier otra página, **sin** los fijos ni los pegajosos ya pegados;
  - detrás, la **vista exacta** (todo pintado) y la lista de rectángulos donde quedan los fijos y los pegajosos pegados.
- `src/arch/x86_64/web_r3.c`: el núcleo corre el fondo como en cualquier página y encima copia esos rectángulos, quietos,
  desde la vista exacta. La cabecera se queda en su sitio y el resto de la página se mueve al momento.
- `src/apps/web_layout.c`: `wl_paint` tiene un modo «fondo» y un modo «apunta dónde quedan». Para cada pegajoso calcula hasta
  dónde se puede desplazar la vista sin que cambie (sigue pegado; sigue suelto; sigue topado con el final de su padre). Ese
  margen va con el fotograma (`fix_symin`, `fix_symax`): fuera de él el núcleo no corre nada y el motor repinta, como antes.
- Solo se usa cuando el resultado es exacto. Si no, el fotograma es el de siempre (W3F_FIXED) y no se vuelve a probar en esa
  zona de la página hasta que cambie:
  - un fijo o pegajoso con fondo translúcido, con `opacity`, o con esquinas redondeadas de más de 6 px (lo de debajo se vería
    quieto);
  - más de 16 rectángulos, o que tapen media vista o más;
  - un pegajoso visible que todavía se mueve con la página;
  - una superficie que no da para fondo + vista (pantallas muy grandes).
- `src/core/web_r3_abi.h`: `W3F_CAPAS`, `frame_ovh`, `nfix`, `fix_symin`, `fix_symax`, `fix[16][4]`. El núcleo valida todo lo
  que lee (filas, número de rectángulos, tamaño de la superficie, coordenadas).

Limitación conocida: la sombra (`box-shadow`) que cae fuera de una cabecera fija no se ve mientras se corre el fondo; vuelve
con el siguiente repintado.

## Medidas (QEMU, `navegador medidas`)

| Página | antes (524) | después |
|---|---|---|
| `pesado2.html` (cabecera pegajosa), 20 pasos de rueda | 18 esperas, media 293 ms, la peor 372 ms | 1 espera de 366 ms |
| `capas.html` (3 secciones con títulos pegajosos y una barra fija abajo), 20 pasos | 14 esperas, media 252 ms; 9 de 250 ms o más | 4 esperas (cuando un título se pega o se suelta), media 162 ms; 1 de 250 ms o más |

## Pruebas

| Prueba | Resultado |
|---|---|
| `capas.html` paso a paso hacia abajo y hacia arriba: títulos que se pegan, se empujan al final de su sección y se sueltan; la barra fija quieta | igual que un repintado completo en cada captura |
| `capas2.html` (la barra fija translúcida) | se usa el camino de siempre: se ve el texto debajo de la barra |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, paint, correo, partitura, unidades, fuentes, letra, web, jsrun): 51 bien, ninguna falla |
