# SOMA_1109_ESTADO - la prueba de arranque, los errores de JavaScript del informe y el punto en que queda el proyecto

## Dónde estamos

El estado del navegador, lo que falta por comprobar y los pasos siguientes están en `docs/NAVEGADOR_SIGUE.md`, apartado «En qué punto estamos». `CLAUDE.md` lleva hasta él.

## La prueba de arranque (`tools/boot_smoke.py`)

Al publicar el 1108, el arranque en QEMU se quedó una vez en la etapa 4 y no se subió nada. No se ha podido repetir en 57 arranques, así que **la causa no está demostrada**. Lo que sí estaba mal:

- `publicar.py` le daba 90 s, pero la prueba cortaba siempre a los 30. Ahora espera lo que se le pide.
- Si no llega a tiempo y no hay pánico, lo intenta una segunda vez y avisa de en qué etapa se quedó la primera. Un pánico sigue siendo un fallo a la primera.
- Si falla, dice en qué segundo empezó cada etapa: así se distingue un equipo lento de un cuelgue.

## Lo que salía en el informe del T480s

- **El Mundo y Marca (`processQueue no es una funcion`)**: su gestor de anuncios mira en `Error().stack` desde qué archivo le llaman, y a la traza de SOMA le faltaba el último renglón, el del
  propio guion. Ahora está, como en Chrome.
- **Idealo (`INVALID_MESSAGE`)**: `\p{Pattern_Syntax}` no existía en las expresiones regulares y se tomaba por «letras»; con eso no se pueden leer los textos traducidos de muchas webs. Ahora
  `\p{...}` usa los datos de Unicode 15 (categorías, propiedades y todas las escrituras; 43 KB). Un nombre que no existe es un error de sintaxis, como manda la norma.
- **Conexión segura que no se establece**: el aviso dice la causa.
- Los errores de funciones sin nombre dicen desde dónde se llamaron.

## Pruebas

- `tests/test_motor_web_959.py`, apartado 1109 (`tests/web/traza_1109.html`): lo mismo que da Chrome.
- Las 501 formas de escribir una propiedad, comparadas con Node: solo difieren los caracteres añadidos en Unicode 15.1 y 16.
- `tests/test_regex_843.c`: 4000 expresiones, 0 distintas de V8.
