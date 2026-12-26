# Parche 1205: la unidad S:, una carpeta de SOMA vista desde DOS en vivo

<!-- SOMA_1205_PC_COMPARTIDA -->

Va encima del 1204. El plan está en [SOMA_PC.md](SOMA_PC.md). Completa lo que pidió el autor: pasar archivos entre SOMA y DOS sin apagar nada.

## Qué hace

- La carpeta **`SOMA PC/Compartida`** de Mi unidad es la unidad **S:** de DOS. Lo que se copia en Archivos sale al momento en DOS, y al revés, con la máquina encendida.
- **Se pone sola.** Al encender, si C: ya tiene un DOS instalado (un `AUTOEXEC.BAT`), SOMA deja en C: un programa de medio kilobyte, `C:\SOMA\S.COM`, y añade la línea que lo carga, y `LASTDRIVE=Z` a
  `CONFIG.SYS` si no había ninguna. Se hace una vez: si se quitan esas líneas, no vuelven. Arrancando de un disquete, se escribe `C:\SOMA\S`.
- Si DOS no admite la letra S (sin `LASTDRIVE`), usa la última libre, y lo dice.
- **Nombres largos:** «carta de Ana.txt» es `CART~162.TXT`. Las tres cifras salen del nombre, no del orden: un archivo se llama siempre igual.

## Cómo funciona

- Es el redirector de red de DOS (INT 2Fh, AH=11h), lo que usan las redes y los CD-ROM: DOS no sabe nada de los sectores de esa unidad, así que no hay tabla que estropear.
- `S.COM` (`tests/asm/pc_s_1205.asm`) solo pasa las llamadas a la BIOS de SOMA PC. El trabajo está en `src/apps/pc_red.c`, dentro del proceso aislado.
- Los archivos los toca la ventana (`src/apps/pc_comparte.c`), que **solo trabaja dentro de esa carpeta**: cada trozo de la ruta tiene que ser un nombre de 8.3 y se busca en la carpeta; `..` no existe.

## Comprobado

- `tests/test_pc_red_1205.c`, con ASan y UBSan: las peticiones sobre exFAT de verdad, 600 escrituras sueltas contra un modelo, intentos de salir de la carpeta y 20.000 peticiones con basura.
- Con `PC_DOS=`, un FreeDOS de verdad: `dir`, `type`, `copy`, `ren`, `mkdir`, `del *.*`, `rmdir`, añadir a un archivo, ejecutar un programa desde S:, y ver un archivo copiado desde SOMA con DOS en marcha.
- `tests/prueba_somapc_s_1205.py`: lo mismo en SOMA entero con QEMU y un pendrive de verdad.
- **Sin probar**: MS-DOS 6.22 y el T480s.

## Lo que falta

- Los atributos (oculto, solo lectura) no se guardan, y la fecha que ponga un programa de DOS tampoco: queda la de cuando se escribió.
- SMARTDRV y SHARE no se han probado con S:.

## Archivos protegidos

No toca ninguno.
