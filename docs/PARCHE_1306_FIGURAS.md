# Parche 1306: de un SVG que se mueve, solo lo que cambia

<!-- SOMA_1306_FIGURAS -->

Va encima del 1305. El plan está en [NAVEGADOR_FLUIDEZ.md](NAVEGADOR_FLUIDEZ.md).

Al girar un anillo, mover una aguja o rellenar una barra dentro de un `<svg>`, se dibujaba el `<svg>` entero en cada cuadro, y si tenía un filtro de CSS (una sombra) se volvía a
desenfocar entero. En la página de los anillos de Atlantis, unos 14 cuadros por segundo.

## Qué cambia

- **Lista de lo que se pinta** (`svgd_apunta`, `web_svgd.inc`): cada figura deja un número (sus bordes ya colocados y su pintura) y su rectángulo. Se compara con la de la vez anterior y se dibuja
  solo donde hay algo distinto (`svg_cambia`, `web_svgdom.inc`; `svgd_pinta_zona`). Con máscaras, recortes, grupos con opacidad, imágenes o letras con degradado no se intenta; si cambian más de
  tres cuartas partes, entero.
- **Los filtros, por zonas** (`paint_efecto`, `fb_firma_rejilla`): cada cuadro de 64 x 32 depende de lo que tiene a la distancia que alcanza el filtro, y no de toda la caja. Vale para cualquier
  elemento con `filter`, no solo para los SVG.
- **`fb_mezcla_pre` se apunta por cuadros**, no por filas enteras.

## Medido (ms de pintar por cuadro, dos medidas de cada uno)

| página | antes | ahora |
|---|---|---|
| Atlantis, girando un anillo | 103 / 85 | 17 / 16 |
| Atlantis, girando dos a la vez | 90 / 78 | 27 / 24 |
| contador en una tarjeta con sombra | 12,5 / 11 | 4,7 / 4,4 |
| 200 círculos que cambian todos | 15 / 14 | 15 / 17 |

Lo último no mejora: si cambia todo, hay que dibujarlo todo.

## Comprobado

- `BANCO_SVG=1` compara cada `<svg>` dibujado a trozos con el entero, y `BANCO_VENTANA=3` la ventana. `tests/web/1306/figuras.html`: figuras de todas las clases que cambian al azar; diez semillas, mal 0.
- `test_motor_web_959 --solo=1306`; averías puestas a propósito en los números, los rectángulos, los degradados y el alcance del filtro, detectadas. ASan y UBSan, sin avisos.

## Archivos protegidos

Ninguno.
