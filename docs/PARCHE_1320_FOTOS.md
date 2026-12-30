# Parche 1320: las fotos a otro tamaño se ven como en Chrome, sin escalones

<!-- SOMA_1320_FOTOS -->

Va encima del 1319. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Casi ninguna foto de una web se enseña a su tamaño. Hasta ahora, al agrandarla (y al encogerla a menos de la mitad) cada punto se cogía del más cercano: escalones en los bordes y en las letras, y líneas finas que desaparecían. Es lo que más se notaba al comparar una página con Chrome.

## Qué cambia

- **Al agrandar**, cada punto sale de los dos vecinos de cada eje. **Al encoger**, es la media de lo que tapa, con lo que le toca de cada uno. Hasta tres veces más pequeña, la media es exacta; de ahí para abajo, dieciséis muestras repartidas (antes, nueve).
- **La transparencia** cuenta en la mezcla: los bordes de un icono ya no cogen el color de lo que no se ve.
- **`image-rendering: pixelated`** (y `crisp-edges`) deja el punto más cercano, para los juegos y el arte de píxeles.
- Vale para las fotos, los fondos, el cartel de un vídeo y los `<canvas>` enseñados a otro tamaño.
- **`object-fit` y `background-size`** calculan la proporción con seis cifras y redondean; antes con tres, y a una foto con `cover` le podía faltar un punto en un borde.

## Medido

Diferencia con Chrome en la página de prueba, de 0 a 255:

| | Antes | Ahora |
|---|---|---|
| Media | 3,76 | 0,16 |
| Puntos que se apartan más de 7 | 18.622 | 1.676 |

En la máquina de la sesión, escalar cuesta: de 800×450 a 1600×900, 4,7 ms; de 3000×2000 a 1200×800, 11,5 ms. Cada foto se escala una vez y se guarda. Las webs grabadas tardan lo mismo que antes.

## Cómo está hecho

`src/apps/web_escala.inc`: primero a lo ancho (cada fila del original, una sola vez) y luego a lo alto, con los cuatro componentes en una palabra de 64 bits. Sin coma flotante ni SSE.

## Pruebas

`tests/web/1320/fotos.htm`: 39 puntos con el color que da Chrome. ASan sin avisos.

De paso, `test_pc_ide_1220` ya se puede ejecutar solo: usaba un disco que dejaba hecho otra prueba.

## Sin comprobar

- No está medido en el T480s. Lo que más puede pesar es un juego en un `<canvas>` agrandado a toda la pantalla, que se escala en cada fotograma: ahí `image-rendering: pixelated` es más barato.

## Archivos protegidos

Ninguno.
