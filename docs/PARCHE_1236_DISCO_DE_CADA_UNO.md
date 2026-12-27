# Parche 1236: cada ordenador, con su disco duro

<!-- SOMA_1236_DISCO_DE_CADA_UNO -->

Va encima del 1235. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

En SOMA PC y en SOMA MAC había un solo disco duro para todos los ordenadores. Un 8086 no hace nada con Windows 95, y un Pentium MMX sí: instalar en uno estorbaba a los demás.

## Qué cambia

- **Cada ordenador recuerda su disco duro.** En SOMA PC, su `C:`; en SOMA MAC, sus dos discos. Al elegir otro ordenador se pone el suyo, y se dice cuál es.
- **Se ve en cada tarjeta**, debajo del procesador o del Mac: «C: Disco 486», «sin disco».
- **Los discos nuevos llevan el nombre de su ordenador**: `Disco 486.img`, `Disco Plus.img`.
- **Dos ordenadores pueden llevar el mismo**: basta con elegir el mismo archivo en los dos.
- Los disquetes y el CD siguen siendo comunes: son los que están puestos, sea cual sea el ordenador.

## Lo que ya había

No se pierde nada. Con la configuración de antes, **todos empiezan con el disco que había**, y desde ahí cada cambio se queda en el ordenador en el que se hace. Para darle a uno un disco propio: elegirlo, expulsar `C:` y pulsar «Crear uno». Expulsar no borra el archivo.

Si se cambia de ordenador mientras se está haciendo un disco, el disco acaba en el que lo pidió. Al jugar a un juego de `C:\JUEGOS` con otro procesador, el disco es el del ordenador elegido, donde está el juego.

En la Terminal, `abrir somapc modelo 486` y `abrir somamac modelo se` dicen también el disco.

## Pruebas

`test_pc_app_1203` y `test_mac_app_1224`: un disco por ordenador, el mismo en dos, ir y volver, y la configuración de antes. Las pruebas en QEMU, con los nombres nuevos.

## Archivos protegidos

No toca ninguno.
