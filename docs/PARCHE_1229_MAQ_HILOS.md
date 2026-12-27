# Parche 1229: SOMA PC y SOMA MAC, sin parar el escritorio ni pisarse entre hilos

<!-- SOMA_1229_MAQ_HILOS -->

Va encima del 1228. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Primero de la serie de estabilidad: lo que pasa cuando varios hilos tocan a la vez SOMA PC y SOMA MAC. En el núcleo de SOMA los hilos se turnan en puntos concretos, y **leer o escribir en un disco es uno de ellos**: mientras uno espera al pendrive, otro puede cambiar lo que el primero estaba usando.

## Lo que se encontró

1. **Un sector escrito en el disco que no era.** El hilo de la máquina escribía en «el disco que hay puesto en A:», mirando la misma variable que cambia la ventana. Si se cambiaba de disco mientras se esperaba al pendrive, el sector del viejo acababa dentro del nuevo. Ahora la máquina tiene su copia y solo cambia de disco entre un paso y otro.
2. **El escritorio se paraba al encender.** Lanzar el proceso, medir los discos y preparar `S:` lo hacía el hilo del escritorio. Medido en QEMU: **324 ms** quieto con el Pentium MMX. Con un pendrive ocupado podían ser segundos. Ahora lo hace el hilo de la máquina: **41 ms**, lo que tarda en pintar.
3. **Encender dos veces.** El botón y la Terminal a la vez pasaban los dos la comprobación y cada uno lanzaba su proceso. Ahora el turno se coge de golpe.
4. **La configuración, a medio escribir.** Tres hilos guardaban `/etc/somapc.conf` con el mismo búfer. Escribe uno; si otro quiere mientras tanto, ese mismo la repite al acabar.
5. **Lo de fábrica encima de lo tuyo.** Quien abría la ventana mientras otro hilo leía la configuración seguía con la de fábrica, y al tocar algo la guardaba. Ahora espera a que se lea.
6. **10 MB ocupados hasta reiniciar.** Las imágenes de la pantalla y el sonido no se soltaban al apagar.
7. **Un programa podía impedir el apagado** pidiendo archivos sin parar. Con el apagado pedido, a los dos segundos se corta.
8. **La memoria de parámetros del Mac** se guardaba también si no había llegado a encender: se perdía la buena.

Además, elegir un disco que no vale ya no quita, ni un instante, el que estaba puesto.

## Pruebas

`test_mac_app_1224` cambia el disco justo mientras se escribe un sector: con el código de antes, el sector va al disco nuevo. En QEMU, `tests/prueba_hilos_1229.py`: encender con el teclado, con el teclado y la Terminal a la vez, y seis veces seguidas cambiando de disco en marcha; con el código de antes fallan tres de las siete comprobaciones.

## Archivos protegidos

No toca ninguno.
