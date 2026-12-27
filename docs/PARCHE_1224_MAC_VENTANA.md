# Parche 1224: la ventana de SOMA MAC

<!-- SOMA_1224_MAC_VENTANA -->

Va encima del 1223. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué hace

Una aplicación nueva, **SOMA MAC**, con tres ordenadores para elegir: Plus, SE y Classic. Apagada, dice **dónde van las ROM** (`Mi unidad / SOMA MAC / ROM`), abre esa
carpeta con un botón y, en cada ordenador, si la suya está o falta. Se reconocen por su contenido; también las de los modelos que aún no están, y se dice.

- **Dos disquetes y dos discos duros.** Valen las imágenes tal cual, las de DiskCopy 4.2 (solo leer) y los discos enteros con su mapa de particiones (los de los
  adaptadores SCSI modernos). «Crear uno» hace un disco duro de 20, 80 o 250 MB con el formato puesto.
- **Compartida**: una carpeta de SOMA que el Mac ve como un disco. Se pone pulsándola con el Mac encendido y, al arrastrarla a la papelera del Mac (o al apagar), lo
  nuevo y lo cambiado queda en la carpeta. Lo que se borra en el Mac no se borra en SOMA.
- **Arrastrar archivos** encima: una ROM va a su carpeta; una imagen, a la unidad donde se suelta; lo demás, a Compartida.
- **Teclado**: Alt es Comando; Windows y AltGr, Opción. **Alt+Intro**, pantalla completa.
- **Velocidad**: 8, 16, 32 o 64 MHz. Si el equipo no llega, baja sola y lo dice; la hora va siempre bien.
- **El Classic lleva un disco en su ROM**: «Arrancar de la ROM» lo usa, sin poner ninguno.

La estética es la de aquellos ordenadores, con discreción: plástico claro, líneas de un punto, botones blancos y ventanas con la barra rayada. Los dibujos son propios y
no llevan la marca de nadie.

## Cómo está hecho

- Como SOMA PC: la máquina corre en un proceso de ring 3 (`src/user/macsvc.c`, `mac_motor.c`, `src/core/mac_abi.h`) sin archivos, red ni pantalla. La ventana es `mac_app.c`
  y sus dibujos, `mac_aspecto.c`. En AArch64 la máquina va en el núcleo.
- `mac_comparte.c`: la carpeta compartida, sobre `mac_hfs.c`. Lo que escribe el Mac se queda en memoria (hasta 96 MB) hasta que se recoge.
- `gui_pc_completa.c` sirve ahora para las dos ventanas, y `pcx_recibe_en`, para copiar lo que se suelta en cualquier carpeta.
- Órdenes: `abrir somamac roms`, `enciende`, `enciende rom`, `disquete 1 RUTA`, `duro 1 RUTA`, `crea MB`, `compartida pon`, `informe`...

## Comprobado

- `tests/test_mac_app_1224.c`: la ventana entera con la máquina debajo. `tests/test_mac_comparte_1224.c`: la carpeta compartida, con las hfsutils haciendo de Mac.
- `tests/prueba_somamac_1224.py`, en QEMU: la carpeta se crea sola, falta la ROM, se copia y se reconoce, se crea un disco duro, se enciende, se comparte y se apaga.
- **Sin probar: ninguna ROM ni sistema de Apple**, porque aquí no hay. Todo lo anterior es con la ROM de prueba. Si al encender se queda parado, `abrir somamac
  informe` dice dónde.

## Archivos protegidos

No toca ninguno.
