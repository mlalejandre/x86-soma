# Parche 570 — La terminal de texto pide la contraseña de la sesión

<!-- SOMA_570_CONSOLA_CON_LLAVE -->

Hallazgos S5 y S6 del informe de rendimiento y seguridad.

## Lo que se comprobó en marcha

- **Con el escritorio en marcha** la consola serie no es una puerta aparte: lo que llega por ella entra como si fuera el teclado.
  Con la pantalla bloqueada, lo que se escribe por la serie va al campo de la contraseña (`[BLOQUEO] contrasena incorrecta`), no a
  una terminal. Ahí no había fallo.
- **El fallo real**: con contraseña de sesión puesta, la entrada «SOMA - Terminal (modo texto)» del menú de arranque abría la
  terminal de SOMA sin pedir nada, por teclado y por la consola serie. Quien tuviera el equipo delante (o un cable serie) se
  saltaba la pantalla de bloqueo con reiniciar y elegir esa entrada.
- **S6** (órdenes de depuración destructivas: `panic`, `crash`, `hang`, `oomtest`, `deadlock`, `sector_write`, `fs-format`): ya
  están fuera del alcance del agente, porque ninguna lleva la marca `CMD_F_SAFE` y el agente solo puede ejecutar las que la llevan
  (`AGENT_DENIED: comando no autorizado`). Se quedan disponibles para la persona y para las pruebas, que las usan.

## El cambio (`src/agent/shell.c`)

`shell_pide_llave`: si `/etc/secreto/sesion.conf` tiene una contraseña válida, la terminal de texto la pide (sin eco) antes de
aceptar órdenes cuando se llega a ella sin haber desbloqueado:

- al arrancar en el modo Terminal del menú de arranque;
- si el escritorio se cierra con la pantalla bloqueada.

La comprobación es la misma que la de la pantalla de bloqueo (`sesion_verifica`, PBKDF2) y los intentos fallidos esperan lo mismo
(`sesion_espera_ms`: nada los tres primeros, luego 1, 2, 4... hasta 30 s). Sin contraseña puesta, o saliendo del escritorio ya
desbloqueado, no cambia nada. El hilo de órdenes de prueba (`opt/soma/cmds`) no pasa por la terminal y sigue igual.

## Comprobado

- QEMU: primer arranque escribe una contraseña en `/etc/secreto/sesion.conf`; segundo arranque eligiendo «Terminal» en GRUB y
  escribiendo por la consola serie: `echo ANTES` se toma como contraseña (incorrecta), `clave1234` da paso y `echo DENTRO_OK`
  responde. Arrancando en el escritorio, la pantalla de bloqueo sale como siempre.
- `make WERROR=1` en x86_64 y en aarch64; `make ci`.
- Necesita `make`.
