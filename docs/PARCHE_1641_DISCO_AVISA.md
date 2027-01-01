# Parche 1641: los discos avisan

<!-- SOMA_1641_DISCO_AVISA -->

Va encima del 1640 y hace lo mismo con los discos NVMe y SATA.

Cada lectura o escritura se esperaba dando vueltas, con el núcleo 0 al máximo. Ahora, si no acaba en unos microsegundos, el hilo duerme y el disco avisa al terminar.

Copiar 4 MiB de un NVMe a un SATA y vuelta en QEMU, con los dos frenados a 2 MB/s:

| | Antes | Ahora |
|---|---|---|
| Tiempo | 8,1 s | 8,1 s |
| Procesador mientras copia | 99 % | 9 % |

Los discos lentos ganan mucho. Un NVMe rápido contesta casi siempre en menos de 0,1 ms, y ahí la diferencia es pequeña. Arrancando desde el pendrive, como en el T480s, lo que cuenta es el 1640.

Tampoco se fía de un disco hasta verle avisar seis veces seguidas, y vuelve a preguntar si falla. `irq` enseña el estado; `soma.disco_avisa=off` lo quita.

## Pruebas

- `tests/prueba_discos_1641.py`: esa copia, comparando los octetos desde fuera de la máquina, y que no se escriba nada más.
- `tests/prueba_avisos_1640.py`: USB, NVMe y SATA a la vez.
