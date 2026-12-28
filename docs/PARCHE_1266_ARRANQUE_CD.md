# Parche 1266: SOMA PC arranca desde un CD

<!-- SOMA_1266_ARRANQUE_CD -->

Va encima del 1265. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Para qué

Muchos sistemas vienen en un CD que se instala solo. Hasta ahora hacía falta además un disquete de arranque. Ahora basta con poner el CD y encender.

## Qué hace

1. Si hay un disquete de arranque en A:, manda él, como siempre.
2. Si C: está vacío (o es un disco nuevo de SOMA, sin sistema), **arranca del CD sin preguntar**.
3. Si C: ya tiene un sistema y el CD es de arranque, pone «Hay un CD de arranque. Pulsa una tecla para usarlo...» durante cuatro segundos. Si no se toca nada, sigue con C:. Así, los instaladores que se reinician a la mitad continúan solos.

Los CD que no son de arranque (los de juegos, casi todos) no cambian nada. Los juegos que se abren desde su icono tampoco preguntan.

Vale en el 286, el 386, el 486, el Pentium y el Pentium MMX.

## Cómo está hecho

- `src/apps/pc_torito.inc`, dentro de `pc_bios.c`: la norma El Torito. El disquete que trae el CD ocupa el sitio de A: y la A: de verdad pasa a ser B:; el programa suelto lee el CD por la unidad E0h (INT 13h, 41h, 42h, 48h y 4Bh).
- El aviso de un disco C: vacío habla también del CD. Los discos ya creados conservan el de antes.

## Comprobado

- `test_pc_torito_1266`: nueve situaciones, con programas de arranque propios.
- FreeDOS 1.4: sus dos CD (uno con disquete dentro y otro sin él), en marcha desde el CD y hasta el instalador.
- **ReactOS 0.4.14**, el sistema libre que imita a Windows NT, en el Pentium MMX: instalado desde el CD en un disco de 2 GB, con sus dos reinicios, hasta llegar a su escritorio.
- **Sin comprobar**: los CD de Windows 98, NT y 2000, que usan la misma norma. El de Windows 95 no es de arranque.

## Archivos protegidos

No toca ninguno.
