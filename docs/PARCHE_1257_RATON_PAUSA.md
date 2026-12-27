# Parche 1257: el ratón en los juegos de SOMA PC, y un botón de pausa

<!-- SOMA_1257_RATON_PAUSA -->

Va encima del 1256. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## El ratón en los juegos

Muchos juegos de MS-DOS (los de disparos en primera persona, sobre todo) no miran dónde está el puntero, sino cuánto se ha movido el ratón, para girar. Tenían tres problemas:

- **A pantalla completa, al llegar al borde se dejaba de girar.** Ahora lo que se empuja contra el borde se sigue contando.
- Si el juego encerraba su puntero en un trozo de la pantalla, el movimiento no le llegaba.
- Los juegos que devuelven el puntero al centro después de cada mirada veían saltos. Ahora se nota que lo hacen y se les da solo lo que se ha movido.

No hay que capturar el ratón ni aprender ninguna tecla. **Para jugar con ratón, lo mejor es la pantalla completa** (Alt+Intro): en la ventana, el puntero se sale al llegar al borde.

Vale para el controlador de ratón que trae SOMA PC (INT 33h). El de Windows no cambia.

## Pausa

SOMA PC y SOMA MAC tienen un botón **Pausa** junto al de pantalla completa o al de reiniciar. El ordenador se queda como está y se calla. Sigue al pulsar la pantalla, Intro, la barra espaciadora o el botón. También `abrir somapc pausa` y `abrir somamac pausa`.

El reloj del ordenador también se para: al seguir, va atrasado lo que haya durado la pausa.

## Cómo está hecho

- `pcm_raton` y `pcm_raton_empuja` (`src/apps/pc_raton.c`); `raton_ex` y `raton_ey` (`src/core/pc_abi.h`); `empuja` (`src/ui/gui_pc_completa.c`).
- `g_pausa`, en `pc_app.c` y `mac_app.c`: su hilo deja de dar tiempo a la máquina.

## Comprobado

- `test_pc_vga_1206`: el puntero encerrado, contra el borde y con un programa que lo devuelve al centro.
- `test_pc_app_1203` y `test_mac_app_1224`: en pausa no avanza, se ve que lo está, y sigue de las tres maneras.
- **Sin comprobar**: con un juego de verdad y con un ratón de verdad.

## Archivos protegidos

No toca ninguno.
