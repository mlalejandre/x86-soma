# Parche 705 — MSX en Consolas

<!-- SOMA_705_MSX -->

El **MSX** (la norma de ASCII y Microsoft, 1983), tratado como consola de cartuchos y en su proceso de ring 3 como las demás.

## Lo que se emula

- **`src/apps/ay8910.[ch]`**, el General Instrument AY-3-8910:
  - tres tonos con periodo de 12 bits;
  - ruido con su registro de 17 bits;
  - el mezclador;
  - la envolvente de 16 pasos con sus formas (continuar, atacar, alternar, mantener);
  - el volumen logarítmico.

  La salida del chip es positiva y se le quita la continua. Va a la mitad del reloj de la CPU.
- **`src/apps/msx.[ch]`**, el ordenador:
  - **Slots:** el 0 con la BIOS (y el logotipo de C-BIOS en 8000), el 1 con el cartucho, el 2 vacío y el 3 con 64 KB de RAM,
    elegidos por página con el PPI 8255. Es la misma configuración que la máquina C-BIOS de openMSX.
  - **El teclado entero**, en la matriz de 11 filas del MSX, y los dos joysticks, que se leen por el registro 14 del AY.
  - **Cartuchos sin mapeador**, de 8 a 64 KB, puestos donde dice su cabecera: 4000; 8000 para los de BASIC; 0000 para los de
    48 y 64 KB que la tienen en el segundo trozo.
  - **MegaROM:** Konami, Konami con SCC, ASCII 8 KB y ASCII 16 KB, adivinados como hacen los emuladores: por las escrituras
    `LD (nnnn),A` del código en las direcciones de cada mapeador.
  - **El SCC de Konami:** cinco canales de onda de 32 muestras (el 4 y el 5 la comparten), visible con el banco 3F en 9000.
  - La espera del M1 del MSX (un ciclo más por instrucción).
  - El bus a FF al atender la interrupción, así que hay RST 38 aun en IM 0; sin eso C-BIOS se reiniciaba. La SG-1000 también lo
    tiene ahora.
  - NTSC o PAL, y partidas guardadas.
- **Archivos:** `.mx1`, y `.rom` solo si empieza por «AB» (`.rom` lo usan muchas cosas). Las partidas van a `/msx`.

## La BIOS

Se pone como la de la ColecoVision, en `roms/bios`: la de un MSX (`MSX.ROM`) o **C-BIOS**, que es libre (licencia BSD) y se
descarga de cbios.github.io (`cbios_main_msx1.rom` y, para el logotipo, `cbios_logo_msx1.rom`). Si falta, el aviso explica de
dónde sacarla.

## El teclado

- `emu_sis` tiene un campo nuevo, `teclado`, y el ABI del proceso pasa a la **versión 4**: en cada cuadro le llegan las 256 teclas
  del PC (un bit cada una). Solo se mandan mientras la ventana está en el juego.
- Letras, cifras, signos, espacio, Intro, Mayúsculas, Ctrl, Bloq Mayús y los cursores van a sus teclas del MSX. F1-F4 son F1-F4.
  Alt es GRAPH y Alt Gr, CODE.
- Esc, Tab, F5 y F8 son de la ventana (pausa, reinicio, guardar, cargar). Por eso F5, STOP, ESC, TAB y SELECT del MSX van a
  F9, F10, F11, F12 y Re Pág.

## La Juegoteca

Ficha de la norma (fabricante: «ASCII / Microsoft») y 16 juegos de cartucho de MSX1 (`src/apps/juegoteca/msx.txt`): Knightmare,
The Maze of Galious, Nemesis, Nemesis 2 (el primero con SCC), Salamander, Parodius (el primero de la saga), King's Valley, Penguin
Adventure (con Hideo Kojima de ayudante de dirección), Road Fighter, Yie Ar Kung-Fu, Antarctic Adventure, TwinBee, The Goonies,
Zanac, Eggerland Mystery e Hydlide.

## Pruebas

- **`test_msx_705` (48):**
  - el AY: el la de 440 Hz, la máscara de los registros, las envolventes 0 y 14 y el ruido;
  - el MSX con su cartucho y una BIOS mínima de prueba, escritos en Z80. La BIOS elige los slots, salta al cartucho y atiende la
    interrupción como la de verdad, con JIFFY y el gancho H.TIMI. Comprueba los slots, la imagen, espacio y cursores en la fila
    8, la A en la fila 2, el joystick por el AY, el tono y las partidas guardadas;
  - dónde va cada cartucho sin mapeador;
  - los cuatro MegaROM, adivinados y con sus bancos;
  - el SCC: oculto sin el banco 3F, la onda que se lee, el periodo, el volumen y los canales que comparten onda.
- **`test_mdapp_372` (133):** un `.rom` se juega en el MSX, y la barra espaciadora del PC llega al MSX.
- **Fuzzer** (`fuzz_consolas_571 msx`): 3000 iteraciones limpias, y otras 400 con un MegaROM con SCC.
- **QEMU** (`prueba_consolas_577`, 92 de 92).
- Además, sin incluirlo en el repositorio, **C-BIOS 0.33** de verdad: arranca, enseña su logotipo y su pantalla de texto de 40
  columnas (o «No cartridge found») y pone en marcha el cartucho de prueba.
- Lo que no está: el MSX2 (su V9938), las cintas y los discos, y la SRAM de algunos cartuchos ASCII.
