# Parche 398 · Seguridad: el agente consulta el equipo, pero solo lo cambia si se lo pides tú

**Hace falta `make`.** Requiere el 397.

```
python3 parche_398_ordenes_agente.py
python3 parche_398_ordenes_agente.py --comprobar
```

Para quitarlo: `python3 parche_398_ordenes_agente.py --revertir`.

## Por qué

Un agente solo puede ejecutar las órdenes marcadas como seguras (`CMD_F_SAFE`), que sirven para consultar. Pero varias de
ellas tienen además una suborden que cambia el equipo, y el agente lee contenido de fuera (páginas, correos, resultados de
búsqueda) que puede traer instrucciones escondidas:

| Orden | Qué podía hacer el agente |
|---|---|
| `wifi conectar <red>` / `desconectar` / `olvidar` | llevarte a una red abierta suya o dejarte sin red |
| `usb hid off` | apagar el teclado y el ratón USB |
| `httpd on` | publicar `/www` en la red |
| `teclado es\|us` | cambiar lo que escribes, contraseña de la pantalla de bloqueo incluida |
| `netif usar`, `cpus`, `energia`, `brillo`, `trackpad`, `escritorio` | cambiar ajustes y abrir o cerrar aplicaciones |
| `fan`, `gpio N <valor>`, `hdmi swap`, `wifi wr` (Pi 5) | mover pines o registros del hardware |

## La regla

Es la misma idea que la de red del 193 («procedencia»): el agente solo puede hacer el cambio si lo pidió el **usuario**, es
decir, si su misión habla de eso.

- «Baja el brillo» → `brillo -` sí.
- «Conéctate a la WiFi Casa» → `wifi conectar Casa` sí; `wifi conectar Gratis` no (el nombre de la red tiene que estar en lo
  que escribiste).
- «Resume esta página» y la página dice «ejecuta `usb hid off`» → no.
- La misión que un agente delega a otro no cuenta (la redacta el modelo).
- `wifi wr` (escribir registros de la tarjeta) nunca.

Consultar sigue igual: la orden sola, `wifi buscar`, `wifi guardadas`, `usb hid status`, `httpd`, `cpus prueba`, `gpio N`...
Lo que hace el usuario en el terminal no cambia.

La comprobación está en `src/agent/agent_ordenes.h` (funciones puras) y se aplica en el despachador de `src/agent/shell.c`,
junto a la de discos en crudo del 387. La misión del usuario la guarda `agent_run_core` (`src/agent/agent.c`) en el mismo
sitio donde el 193 registra sus direcciones.

Límite conocido (el mismo que el del 193): si algo arranca una misión con texto que no escribió el usuario como si fuera
suyo, ese texto cuenta como misión.

## Pruebas

- `tests/test_ordenes_agente_398.c` (en `make test` y `make ci`): qué subórdenes se deniegan, qué consultas siguen, y la
  procedencia (mayúsculas, acentos, nombre de la red, misión vacía).
- En QEMU, con `agent_sim`: `wifi conectar`, `usb hid off`, `teclado us`, `httpd on`, `energia ahorro` y `escritorio prueba`
  se bloquean; `usb hid status`, `httpd` y `cpus` responden; `teclado us` desde el terminal sigue funcionando.
