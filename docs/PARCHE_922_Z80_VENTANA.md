# Parche 922: el Z80 ve el 32X por su ventana (SOMA_922_Z80_VENTANA)

## Lo que se vio

El Spider-Man: Web of Fire del 32X no sonaba. El `emulacion.txt` del 920 lo dejo claro: el juego escribia 1 323 296 muestras en el
PWM, pero solo cambiaban 2 veces (silencio), y la Mega Drive tampoco sacaba nada (media 0). Los SH-2 y la 68000 corrian bien.

## Por que

El juego usa el controlador de sonido estandar de Sega para el 32X: el Z80 de la Mega Drive lee la musica del cartucho por su
ventana de 32 KB (0x8000-0xFFFF del Z80, con el banco en 0x6000) y habla con los SH-2 por los registros de 0xA15100. Con el 32X
en marcha el cartucho esta en 0x880000 y 0x900000 (para la 68000 y para el Z80), y los registros del 32X solo existen en su mapa.

La ventana del Z80 iba directa a la Mega Drive (`md_lee8`/`md_esc8`), sin pasar por el mapa del 32X: leia 0xFF en lugar de la
musica y lo que escribia en los registros del 32X se perdia. Sin musica, ni FM ni PWM.

## El arreglo

`src/apps/md_core.c`: la ventana del Z80 usa el mapa de la 68000 del anadido que haya (`m->ext`: el 32X o el Mega-CD), como el
hardware y PicoDrive. Las reglas de siempre siguen: el Z80 no ve la RAM de la 68000 ni el VDP. Sin anadido, igual que antes.

## Prueba

`test_32x_922`: un programa del Z80 pone el banco en 0x880000, lee «SE» de la cabecera del cartucho, cambia a 0xA10000 y escribe
en COMM0 (0xA15121). Sin el arreglo lee `FF FF` y COMM0 se queda a 0; con el, «SE» y 0x5A. Con el adaptador del 32X apagado, en
0x880000 no hay cartucho. Siguen pasando las pruebas del 32X (711, 906, 920), del Mega-CD y de la Mega Drive.

Puede que esto arregle tambien parte de la imagen del Spider-Man (si el juego espera al sonido para seguir); si siguen los recuadros
azules, el siguiente `emulacion.txt` lo dira.
