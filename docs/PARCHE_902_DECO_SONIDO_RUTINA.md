# Parche 902 — Prueba de sonido con controladores que piden la canción por su dirección

<!-- SOMA_902_DECO_SONIDO_RUTINA -->

Sexto de la serie del Deconstructor como herramienta de mods. Lo que pidió el autor sobre el sonido: sacar de la ROM **todas** las
canciones y efectos, no solo lo que sonó al jugar.

La prueba de sonido del 887 ya lo hacía con los controladores que piden cada canción con un **número**, como SMPS, el de Sonic. El
juego deja el número en un buzón y el controlador lo recoge, así que se probaban los números del 1 al 255. Pero otros controladores
piden la canción con su **dirección en la ROM**: Echo, el de los juegos de Sik como Dragon's Castle, recibe en `a0` la dirección de
la canción o del efecto. Con ellos el buzón no servía y solo salía la música de los 30 s.

## Cómo se hace ahora

1. **Al jugar.** Cada vez que la 68000 escribe en la RAM del Z80 (es decir, cuando le pide algo al controlador), se apuntan las
   rutinas que hay en la pila en ese momento: la más interna y las tres de fuera. Con lo del 898 ya se sabe con qué registros se
   llamó a cada una.
2. **La receta.** Si no hay buzón de números, se toma el final de los 30 s y se graba lo que suena sin pedir nada (la referencia).
   Después se prueba cada rutina de esas, de la más usada a la menos, con cada registro de `a0` a `a6`:
   - se la llama con el registro apuntando a una dirección que el juego le pasó al jugar;
   - los demás registros van como cuando el juego la llamó, para que sea el mismo comando: canción o efecto;
   - la llamada usa una pila por debajo de la del juego, para no pisarla;
   - cuando vuelve, la 68000 sigue donde estaba y la consola juega 3 s sin que el juego pida nada más al Z80.

   Si suena algo distinto de la referencia, la receta vale.
3. **Todas.** Con la receta se prueban las direcciones hermanas:
   - las de las tablas de la ROM donde está la vista;
   - los `lea`/`movea.l` del código al mismo registro **seguidos de una llamada a esa rutina**. Sin esta condición salían «canciones»
     de basura: Echo toca lo que le den.

   Cada sonido distinto se graba entero, como en el 887: `musica/sonido_XXXXXX.vgm` y `.wav`, donde XXXXXX es su dirección. Se
   apunta en `musica/prueba_de_sonido.txt` y `juego.txt` lo cuenta.

## Comprobado

**Dragon's Castle (libre).** Antes: «no se encontró el buzón del sonido». Ahora salen **los 16 efectos** de su código fuente (Jump,
Swim, Attack, Quake, Magic, DarkMagic, Transform, Metal, Hit, Hurt, Demolish, Health, Supermagic, 1up, Key, Pause). Están en la
tabla `SfxList` ($02AA3C) y todos tienen sonido de verdad. No sale ninguna canción, y es correcto: esta versión está montada sin
música (`HAS_MUSIC equ 0` en su fuente). Tarda 11 s más.

**Miniplanets.** Su controlador sí usa buzón de números: sigue sacando sus 14 canciones como antes.

**`tests/test_deco_902.c`.** Un cartucho con su propio controlador en el Z80, escrito a mano (54 bytes):

- espera un 1 en `$1FFF` y la dirección de la canción en `$1FFD`–`$1FFE`;
- la borra y toca sus bytes en el PSG hasta un 0.

El juego solo pide la primera de una tabla de tres. Se comprueba:

- que el buzón de números no vale aquí (sin dirección no suena nada);
- que la prueba por la rutina saca las tres, con sonido de verdad en los WAV;
- que la carpeta da la misma ROM.

Sin la prueba por la rutina (mutación), fallan 5 comprobaciones. Las del 887 y el 734 siguen bien.
