# Parche 792: el Deconstructor completo (19): Amstrad CPC

Marca: `SOMA_792_DECO_CPC`. Decimonoveno de la serie «el Deconstructor completo»: el Amstrad CPC entra en el Deconstructor con
las instantáneas (`.sna`) y los discos (`.dsk`) que abre SOMA. Es el motor del C64 (parche 791) con el Z80 de `deco_z80.c`.

## La ROM del CPC

Como para jugar, hace falta la ROM del sistema del jugador (y AMSDOS para los discos; el BASIC puede ir aparte), de `roms/bios`.
El núcleo las busca como en Consolas y las manda al proceso aislado con sus largos delante (12 bytes: sistema, AMSDOS, BASIC). Sin
la del sistema, el error lo dice; un disco sin AMSDOS, también.

## Lo que sale

```
juego.txt        el formato y la ficha
mapa.txt         consola: cpc; cpu: z80
codigo/cpc_XX.asm   el archivo por cada 64 KB: cada trozo que el Z80 ejecutó desde la RAM, con rom y org; etiquetas L03_4000
fotos/, musica/ (WAV del AY), cobertura.txt (con la lista de trozos), vista_previa.png
```

cpc.c avisa de cada instrucción (`deco_traza`) y `cpc_vista` dice qué ve el Z80 (la RAM en su configuración o la ROM). Lo que se
ejecuta desde la RAM se busca en el archivo: en una instantánea es la RAM tal cual (detrás de su cabecera de 256 bytes); en un disco,
los sectores. El CPC no tiene sprites (la pantalla es la RAM), así que no hay PNG de gráficos.

## Pruebas

- `tests/test_deco_792.c` (en `make test`), con la instantánea y la ROM del sistema de prueba de `tests/cpc_prueba_736.py`: da la
  misma instantánea con el código del Z80 en `$4000`; un cambio en el código llega; sin la ROM del sistema, el error.
- `tests/prueba_consolas_577.py` (con `SOLO=cpc`): en QEMU, en el proceso de ring 3.

## Lo siguiente

Las demás, una por parche (Neo Geo Pocket, Neo Geo CD, Mega CD).
