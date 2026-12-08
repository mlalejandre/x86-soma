# Parche 611 — Cortafuegos de entrada y conexiones abiertas

<!-- SOMA_611_CORTAFUEGOS -->

Sugerencia 21 de la valoración: un cortafuegos de entrada sencillo, por servicio, con la lista de conexiones abiertas en Red
local.

## Qué hace

- **Por servicio**, «todos», «solo la red local» o «nadie». La red local es la subred propia o 169.254/16.
  - **Servidor web** (puerto 80, los servicios TCP que escuchan): por defecto, solo la red local, como prometía el panel web.
    Antes no se comprobaba.
  - **Ping**: por defecto, solo la red local.

  Lo que no se deja entrar se descarta sin contestar.
- **Interruptor general**: «Cortado» no deja entrar nada que no se haya pedido.
- **Sigilo** (activado por defecto): a un puerto cerrado no se contesta, ni siquiera con un RST. Desde fuera no se sabe si el
  equipo está ahí.
- Lo que sale, y sus respuestas, no se toca: navegar, el correo, la IA, DNS y la hora funcionan igual.
- Se recuerda en `/etc/cortafuegos.conf`. Se cuentan los intentos bloqueados.

## Dónde se ve

- **Red local > Conexiones** (botón arriba a la derecha del mapa, o tecla C):
  - el interruptor general;
  - cada servicio con sus tres opciones y lo bloqueado;
  - el sigilo;
  - las **conexiones TCP abiertas**, con su estado, el puerto propio, con quién, el servicio («web segura», «correo», «DNS»…) y
    si es entrante o saliente.

  Se actualiza sola.
- **Orden `cortafuegos`** con las opciones `[estado] | <web|ping> todos|local|nadie | cierra | abre | sigilo si|no`. El agente
  puede mirarla, pero no cambiarla.

## Comprobado

- `tests/test_cortafuegos_611.c` (anfitrión, en `make test`): qué es red local (subred, /16, enlace local, sin IP) y la
  decisión con cada regla y con el interruptor.
- `tests/prueba_cortafuegos_611.py` (QEMU, con puertos del anfitrión reenviados al 80 y al 81 de SOMA). Comprueba que:
  - el servidor web contesta a la red local;
  - con «nadie» no contesta, y con «cierra» no entra nada;
  - con «abre» vuelve a contestar;
  - un puerto cerrado con sigilo deja la conexión colgada, y sin sigilo la corta al momento;
  - la orden dice lo bloqueado;
  - Red local > Conexiones lo enseña (captura).
- Las pruebas de la pila TCP/IP del anfitrión (incluido el fuzzing) siguen pasando. Allí el cortafuegos no está enlazado y la
  pila se comporta como antes.

Necesita `make`.
