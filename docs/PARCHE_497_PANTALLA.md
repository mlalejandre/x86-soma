# Parche 497 · SOMA mira la pantalla cuando se lo pides

Petición del propietario: «acceso del sistema a las capturas automáticas de la pantalla cuando se le pide a SOMA que analice algo
que estoy viendo en pantalla, o cuando no sé cómo hacer algo».

## Qué hace

- **Cuándo mira.** Si la petición habla de lo que se ve —«analiza lo que estoy viendo», «¿qué hay en mi pantalla?», «explícame
  este error», «léeme lo que pone», «resume esta página», «¿qué opinas de este gráfico?»— o pide ayuda con lo que hay delante
  —«¿cómo hago esto?», «no sé qué hacer aquí», «¿en qué botón le doy?», «ayúdame con esta aplicación»—, SOMA mira la pantalla.
  Las preguntas generales no («¿cómo hago una tortilla?», «explícame la relatividad»), ni las órdenes sobre la pantalla en sí
  (captura, brillo, fondo de pantalla). Lo decide `ar_pantalla` (`src/agent/agent_ruta.c`).
- **Qué ve.** Lo que el usuario estaba mirando: al abrir el panel de SOMA (tecla Windows) se copia la pantalla **de antes** de
  pintar el panel (sin el panel ni el puntero), reducida a 1280 px de ancho; con el dictado (Alt), al empezar la misión. La copia
  solo se hace si hay ventanas abiertas y cuesta unos milisegundos (no se codifica hasta que hace falta).
- **Cómo contesta.** El hilo de SOMA codifica la copia en JPEG y se la da al modelo de lenguaje **con visión** junto con la pregunta
  y la lista de ventanas abiertas (la de delante, primero). Para «cómo hago…» pide pasos numerados con los botones y menús que se
  ven; para «qué es…» que lea y explique lo que hay, sin inventar. La respuesta sale en la conversación como cualquier otra (y pasa
  por la cola del parche 496).
- **Privacidad.** La imagen solo sale del equipo cuando se pide algo así, y va al modelo configurado (el local o el de la nube que
  se haya elegido). Queda en `/tmp/pantalla_soma.jpg` (se borra al apagar) para ver exactamente qué se envió.
- Si el modelo elegido no ve imágenes, SOMA lo dice: «Elige uno con visión en Ajustes > IA».

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| `tests/test_pantalla_497.c`: 32 peticiones (12 de mirar, 7 de «cómo hago», 13 que no miran) | 32 bien |
| QEMU: Calculadora abierta, panel, «¿cómo hago esto?» | el modelo recibe 1 imagen (la Calculadora y la barra, **sin el panel**), la pregunta y «VENTANAS ABIERTAS: Calculadora (la de delante)»; la respuesta sale en el panel |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); pruebas del anfitrión relacionadas (14 grupos: rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint) bien, ninguna falla; x86_64 y AArch64 compilan sin avisos. La batería completa del anfitrión se pasa sobre todo junto en el 504 |

Archivos: `src/ui/gui_pantalla.c` (nuevo), `src/ui/gui_agente.c`, `src/ui/gui_panel.c`, `src/ui/gui.c`, `src/agent/agent_ruta.c`,
`src/agent/agent_ruta.h`, `tests/test_pantalla_497.c`, `Makefile`. Marcas: `SOMA_497_PANTALLA`.
