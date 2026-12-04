# Parche 490 · Sin la tarjeta de consejos al iniciar

Petición del propietario: «eliminar la tarjeta de consejos en el siguiente parche».

## Qué cambia

- **Al encender ya no sale la tarjeta de consejos** («Consejo 1 de 6», abajo en el centro, que pasaba sola cada 6 segundos con
  una barra de tiempo y tapaba lo que hubiera debajo), ni la bienvenida escrita y leída en voz alta que la acompañaba. Con el
  escritorio único (489) sobraba: al arrancar sin ventanas se abre solo el panel de SOMA («Hola. ¿Qué quieres hacer?», con
  «¿Primera vez? Te lo enseño en 2 minutos»), y el escritorio vacío dice «Pulsa la tecla Windows o empieza a escribir».
- **El código del recorrido se ha quitado**, no solo apagado: el dibujo de la tarjeta, el saludo, el conteo de lo ya aprendido
  («¡Eso es!»), lo de apartarse tras 40 teclas, el aviso de la tecla Windows y la lectura y escritura de `/etc/ayuda.conf`.
  Un sistema que tuviera `inicio=1` guardado ya no muestra nada; el archivo se ignora (y «Restablecer todo» lo sigue borrando).
- **La ayuda sigue igual de a mano**: F1 (o la «?» de la barra) abre «Cómo se usa Horizonte», y su botón «Más: la ayuda de SOMA»
  abre la ayuda rápida con todas las teclas. Esa tarjeta pierde la casilla «Mostrar estos consejos al iniciar» (ya no hay consejos
  que mostrar); se cierra con la X, F1 o Esc, y un clic dentro no atraviesa. El recorrido guiado de 2 minutos no cambia.
- `src/ui/ayuda.h` (la lógica pura, probada por `test_ayuda_294`) no se toca: el recorrido sigue ahí sin usarse y se quitará en la
  limpieza del código heredado (491).

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_ayuda_maquina_294.c`, reescrita (65 comprobaciones): 20 s tras encender, aun con `inicio=1` guardado, ni tarjeta, ni saludo, ni voz, ni escritura del archivo; teclas y clics siguen su camino; la ayuda F1 se dibuja solo en su sitio, sin la casilla, con fondo opaco, Esc/X la cierran (también con una aplicación delante); ASCII sin la fuente; de 640×400 a 3840×2160 | PASS |
| `tests/test_ayuda_294.c` (sin cambios) | PASS |
| QEMU, arranque desde el pendrive a 1920×1080: el panel de SOMA se abre solo y no aparece ninguna tarjeta de consejos; Esc, F1 → «Más: la ayuda de SOMA» → la ayuda rápida sin la casilla; Esc la cierra | PASS |
| Todas las pruebas del anfitrión (160) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_490_hz_sin_consejos.py --revertir` y `make`: vuelven los consejos al iniciar y la casilla.
