# Parche 1418: el ayudante de «Crear juegos»

<!-- SOMA_1418_NEOGEO_IA -->

Va encima del 1417.

## Tres maneras de trabajar

1. **Sin IA.** Como hasta ahora. Si no se abre el ayudante, no se llama a ningún modelo.
2. **Una cosa.** Una petición y un cambio. Se enseña antes, con lo que entra y lo que sale.
3. **Un trabajo.** Hasta 14 pasos. En cada uno el modelo cambia algo, SOMA lo monta y le cuenta los errores, y puede pedir que el explorador (1417) juegue un
   nivel. Se ve todo, se puede parar y se deshace de una vez.

## Cómo está hecho

- `src/apps/neo_est_ia.inc`. El modelo es el de SOMA (`llm_chat_texto`), en su propio hilo. Solo devuelve texto.
- Contesta con órdenes: `CAMBIA`, `ARCHIVO`, `NIVEL`, `DIBUJO`, `BORRA`, y en los trabajos también `LEE`, `PRUEBA` y `ACABADO`. El estudio las lee y hace los
  cambios con sus mismas funciones, así que se deshacen igual.
- Los niveles se le enseñan como un dibujo de letras, y los cambia por casillas: `bloque 15 12 12 2 aire`, `pon meta 36 11`.
- Se le pasan `motor/LEEME.txt` (los formatos), el resumen del juego y lo que tienes delante.
- No puede escribir en `motor/`, en `salida/` ni fuera del proyecto.

## Lo que no se ha podido comprobar

Está probado con un modelo de mentira que contesta lo que dice la prueba. Con un modelo de verdad falta ver lo bien que entiende las peticiones; dependerá mucho
de cuál tengas puesto.

## Pruebas

`tests/test_ng_1418.c`: enseñar y esperar, aceptar, decir que no, cambiar un nivel, hacer un dibujo y un personaje, corregir un error, lo que no puede tocar, el
botón de arreglar, un trabajo de cuatro pasos con un foso que no se puede saltar, parar, deshacerlo entero y 400 respuestas estropeadas.
