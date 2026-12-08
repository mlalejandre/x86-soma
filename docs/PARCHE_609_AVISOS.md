# Parche 609 — Centro de avisos y «No molestar»

<!-- SOMA_609_AVISOS -->

Sugerencia 17 de la valoración. Los avisos salían un momento abajo y se perdían. No quedaba registro y no había forma de
silenciarlos.

## Cómo se usa

- **Campana en la barra**, a la izquierda del monitor del sistema. Un círculo rojo dice cuántos avisos hay sin leer.
- **Un clic** abre el cajón de avisos:
  - los últimos, con su hora; si uno se repite seguido sale una vez con «x2»;
  - el interruptor «No molestar»;
  - «Borrar todo».

  Al abrirlo se dan por leídos.
- **No molestar**: los avisos se siguen guardando, pero no salen en pantalla, y la campana aparece tachada. Los urgentes
  (`clip_aviso_urgente`, por ejemplo la batería casi agotada) salen igual. Se recuerda en `/etc/avisos.conf`.
- **Orden `avisos`** con estas opciones: `[lista]`, `nuevo <texto>` (un aviso desde un script o un programa), `borra` y
  `nomolestar si|no`. El agente puede leer los avisos y poner uno, pero no borrarlos ni silenciarlos.

## Qué va al historial

Solo los avisos que informan de algo: los que duran 3 s o más, como Bluetooth, copias, impresión o el aviso del pendrive. Los
avisos breves sobre lo que uno acaba de hacer («Copiado») se ven como siempre y no se guardan. Caben 64 avisos; al llenarse se
va el más antiguo.

## Detalles

- Al cambiar algo de los avisos se despierta el escritorio (`gui_despierta`), para que la barra se repinte aunque no se toque
  nada.
- Al cerrar cualquier menú de la barra se descarta la barra guardada: lo que cambió con el menú abierto se ve al cerrarlo.

## Comprobado

`tests/prueba_avisos_609.py` (QEMU, escritorio de verdad, capturas de la barra). Comprueba que:
- los avisos se guardan y el repetido se cuenta;
- la campana lleva el círculo rojo;
- un clic en la campana abre el cajón;
- con «No molestar» el aviso se guarda y la campana sale tachada y sin círculo;
- «Borrar» vacía el historial y quita el círculo.

`test_hz_geom_471` sigue pasando. x86_64 y aarch64 compilan.

Necesita `make`.
