# Parche 511 · El Correo deja de repintarse sin parar

Petición del propietario: «La aplicación de correo electrónico ralentiza el sistema» (en el ThinkPad va bien; en QEMU, no).

## Qué pasaba

Cada vuelta del escritorio pregunta al Correo si ha cambiado algo (`correo_tick`). Si había cambiado, el Correo subía su número de
versión para que se repintase. Pero en la vuelta siguiente veía ese número nuevo como un cambio más, volvía a subirlo, y así para
siempre: desde el primer cambio (abrir la ventana, un aviso, una sincronización), la ventana entera se repintaba en cada vuelta.
En el ThinkPad sobra potencia y no se notaba. En QEMU, sin aceleración, se comía la máquina.

## Qué cambia

Tras avisar de un cambio, el Correo apunta la versión que acaba de poner. Solo se repinta cuando pasa algo de verdad: un correo,
el aviso que se va, la animación mientras trabaja (cada 250 ms) o el cambio que llega de otro hilo.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, CPU de QEMU en el anfitrión durante 20 s con el Correo abierto y quieto | 1055 ticks, lo mismo que con Ajustes abierto y quieto (1132): el Correo ya no gasta más que una ventana parada |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas (con las del correo) | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint, correo, partitura): 20 bien, ninguna falla |

Archivos: `src/apps/correo.c`. Marcas: `SOMA_511_CORREO`.
