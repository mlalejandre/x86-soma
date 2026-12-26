# Parche 1211: SOMA PC, la lista de juegos de DOS

<!-- SOMA_1211_PC_JUEGOS -->

Va encima del 1210. El plan está en [SOMA_PC.md](SOMA_PC.md).

## Qué hace

- El botón **Juegos** de SOMA PC, con la máquina apagada, enseña los que hay en `C:\JUEGOS`: cada carpeta es un juego. Se copian desde Archivos, en SOMA PC (C:).
- **Jugar** enciende la máquina y arranca el juego solo. Al apagarla, se vuelve a la lista.
- **Cada juego recuerda lo suyo**: la máquina (8086 o 386), la velocidad (también si se cambia jugando) y el programa con el que arranca. SOMA propone el más probable y descarta los de instalar y configurar; pulsando el nombre
  se pasa al siguiente.
- En la Terminal: `abrir somapc juegos` y `abrir somapc juega NOMBRE`.

## Cómo funciona

- `src/apps/pc_juegos.c` lee la carpeta y elige. Al jugar, SOMA escribe `C:\SOMA\JUEGO.BAT`, y una línea en `AUTOEXEC.BAT` lo llama si existe. Encendiendo sin más, ese archivo se deja vacío: DOS arranca como siempre.
- Hace falta DOS instalado en C:. Si no está, lo dice.
- Lo que recuerda cada juego va en `/etc/somapc_juegos.conf`.

## Comprobado

- `tests/test_pc_juegos_1211.c`, en `make test`: qué programa se elige con las carpetas de juegos conocidos, el `.BAT`, lo que se recuerda y archivos con basura.
- `tests/test_pc_app_1203.c`: la lista en la ventana, y que las líneas de `AUTOEXEC.BAT` se ponen una sola vez.
- En SOMA entero con QEMU (`tests/prueba_somapc_juegos_1211.py`): instalar DOS en C:, copiar dos programas, jugar a uno y volver a encender sin él.
- **Sin probar**: juegos comerciales, MS-DOS 6.22 y el T480s.

## Lo que falta

- Que salgan también en la Juegoteca de Consolas, con su ficha y su carátula.

## Archivos protegidos

No toca ninguno.
