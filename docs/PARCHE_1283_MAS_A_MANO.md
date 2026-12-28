# Parche 1283: SOMA PC y SOMA MAC mas a mano, y discos de hasta 2 GB

<!-- SOMA_1283_MAS_A_MANO -->

Va encima del 1282. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que cambia

- **Discos duros mas grandes.** El Pentium y el Pentium MMX ofrecen 500 MB, 1 GB y 2 GB; los demas siguen con los de su epoca (100, 250 y 500 MB). Con `abrir somapc crea MB`, de 10 a 2016 MB.
  Los de mas de 504 MB usan mas cabezas y menos de 1024 cilindros, como las BIOS desde 1994: asi los ven enteros MS-DOS y Windows 95. 2 GB es lo maximo de una particion FAT16.
- **Doble clic en un ordenador** de la lista lo enciende, en SOMA PC y en SOMA MAC. Un clic, como antes, solo lo elige.
- **Al apagar SOMA con un ordenador encendido**, el menu avisa de que conviene apagarlo antes desde dentro, para que su sistema acabe de escribir en el disco.

## Pruebas

- `tests/test_pc_app_1203.c`: el doble clic, los tamanos de cada modelo y los limites de la orden.
- `tests/test_pc_fat_1204.c`: los discos grandes, con la BIOS y la particion de acuerdo.
- A mano: un disco de 2 GB con 1,8 GB copiados desde FreeDOS, comparados byte a byte y sin errores de `fsck`; arranca en el Pentium MMX y en el 486. El aviso al apagar, visto en QEMU.

## Archivos protegidos

No toca ninguno.
