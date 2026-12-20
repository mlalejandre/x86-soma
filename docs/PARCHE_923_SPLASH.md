# Parche 923: el logo de SOMA al arrancar (SOMA_923_SPLASH)

Petición: «splash screen con el logo de SOMA al inicio del sistema; el menú de GRUB desaparece y solo se accede a él con la tecla
m; el splash, lo antes posible, justo después de la BIOS».

## Lo que se ve

1. La BIOS (o el firmware UEFI) termina y GRUB pone el logo: el orbe del escritorio (la esfera negra con su aro y la órbita cian
   inclinada) y «SOMA» debajo, sobre el azul muy oscuro del fondo. Es lo primero que dibuja GRUB, antes de cualquier otra orden.
2. Sin menú. Durante 2 segundos GRUB atiende la tecla **m** (o Esc): sale el menú de siempre, en texto y sin cuenta atrás. Si no
   se toca nada, arranca el escritorio.
3. Mientras GRUB carga SOMA (los ~42 MiB del núcleo y los programas), el logo sigue ahí.
4. El núcleo lo vuelve a pintar igual, en el mismo sitio y a la misma escala (no salta nada), y los mensajes del arranque se
   guardan sin pintarse, hasta que el escritorio toma la pantalla.

En QEMU con OVMF (como el T480s, 2560x1440): el logo de 1 s a ~16 s y luego el escritorio, sin un solo fotograma negro entre
GRUB y SOMA (antes: los mensajes del firmware, el menú 5 s, pantalla negra mientras carga y cientos de líneas de texto).

## Cuándo se ve el texto

- **SOMA - Terminal** (en el menú): el logo deja paso a la terminal, como antes.
- **Un pánico**: el logo se quita y salen los mensajes de antes del pánico (no se pierde nada: se guardaban).
- **`soma.texto`** en la línea de órdenes (con `e` en el menú de GRUB): el arranque de siempre, con todos los mensajes.
- Por la serie sale todo, como siempre (las pruebas automáticas no cambian y siguen sin esperar al menú).

## Cómo está hecho

- `tools/splash_soma.py` dibuja el logo una vez (cairo) y saca dos archivos, que van en el repositorio:
  - `grub/soma_splash.tga` (1920x1080, TGA por tramos, 206 KB): GRUB lo estira a la pantalla con `background_image`. Primero fue
    un PNG, pero GRUB tarda en descomprimirlo (en QEMU, 8 s más de arranque); el TGA por tramos se lee sin descomprimir y no se nota.
  - `src/arch/x86_64/splash_logo.spl` (79 KB): solo el recuadro del logo, en 256 colores y por tramos, con su posición en el dibujo
    de 1920x1080. `bootfb.c` lo incrusta (`.incbin`) y lo pinta con la misma escala que GRUB, y el resto con el color de fondo.
- `grub/grub.cfg` y `grub/grub-t480s.cfg`: `timeout_style=hidden`, 2 s, y una entrada «Menu de arranque (tecla m)» con
  `--hotkey=m` (GRUB atiende las teclas de las entradas aunque el menú esté escondido) que vuelve a leer el archivo con
  `soma_menu=1`. Con el menú abierto no se cuenta otro arranque de prueba de una actualización (586).
- Dos trampas de GRUB que se ven en `test_splash_923`: `terminal_output gfxterm` dentro de un `if` (o con `set default` e
  `insmod test` delante) no llega a poner el fondo, y sin un `clear` justo después no se pinta hasta escribir algo.
- `Makefile`: el logo va en `build/soma.iso`, en `soma-t480s.iso` y dentro del `BOOTX64.EFI` del pendrive (con los módulos `tga`
  y `gfxterm_background`).
- AArch64 no usa GRUB: sin cambios.
- La imagen de QEMU con BIOS (`build/soma.iso`, Multiboot 1) arranca el núcleo en modo texto VGA, sin pantalla gráfica del
  firmware: ahí el logo sale mientras está GRUB y luego el texto de siempre (es la imagen de pruebas). El pendrive (Multiboot 2,
  con pantalla gráfica en UEFI y en BIOS heredada) lo enseña hasta el escritorio.

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_splash_923` (30 comprobaciones: orden de GRUB, tecla m, imágenes en las ISO y el pendrive, el logo del núcleo descomprimido igual que en bootfb.c coincide con el de GRUB, pánico y terminal) | ok |
| `test_grub_492` (las entradas de siempre, en su orden) | ok |
| QEMU q35 + OVMF con `soma-t480s.iso`: logo desde GRUB hasta el escritorio; con m, el menú | ok |
| `grub-script-check` de los dos menús | ok |

## En el T480s

`make t480s-usb` y copiar `build/usb/EFI` al pendrive, como siempre. El logo sale en el modo de pantalla que dé el firmware
(2560x1440 o 1920x1080); si la UEFI del portátil no tuviera alguno, GRUB usa el mejor que haya.
