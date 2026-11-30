# Parche 391 · Estabilidad: un rescate solo sigue si la memoria del núcleo está sana

**Hace falta `make`** (cambian `src/ui/gui.c`, `src/apps/browser.c` y, para la prueba, `gui_fotograma.c` y `shell_apps.c`). Requiere el 390.

```
python3 parche_391_rescate_sano.py
python3 parche_391_rescate_sano.py --comprobar
```

Para quitarlo: `python3 parche_391_rescate_sano.py --revertir`.

## El problema

Punto 7 de la auditoría. Desde el 198 (navegador) y el 221 (escritorio), si una aplicación que corre en el núcleo falla (puntero nulo,
instrucción no válida, pila pisada), SOMA cierra esa ventana y sigue. Es contención, no aislamiento. El fallo puede venir de algo
que ya había estropeado la memoria del núcleo, por ejemplo un desbordamiento que pisó la cabecera del bloque vecino del
montículo. En ese caso, seguir es peor que parar: el siguiente `kmalloc` o `kfree` escribe encima de datos de otro (archivos
pendientes de guardar, la red, otra ventana) y el daño aparece mucho después, lejos de su causa.

## Qué cambia

Tras cada rescate (escritorio y motor del navegador), ya en un contexto normal, se ejecuta `kheap_check()`, que comprueba
cabeceras, colas de control, listas de libres y contadores:

* montículo sano: todo sigue como antes, se cierra la ventana y aparece el aviso;
* montículo dañado: un mensaje claro (`[ESCRITORIO] tras el fallo, la memoria del núcleo está dañada: el sistema se detiene para
  no estropear tus datos`) y el informe de pánico normal, en pantalla y por la serie, con el backtrace.

Para probarlo: `escritorio fallo monticulo` hace que la próxima aplicación que se dibuje desborde un bloque del montículo y falle.
`escritorio fallo memoria` sigue siendo el fallo «limpio», que se rescata.

## Pruebas

* En QEMU, con el terminal abierto:
  * `escritorio fallo memoria`: se rescata, se cierra la ventana y el sistema sigue (`uptime` responde después);
  * `escritorio fallo monticulo`: se rescata, `kheap_check` encuentra el desbordamiento («desbordamiento de buffer en bloque
    asignado») y el sistema se detiene con el informe de pánico.
* `make ci`, `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1`, `boot-smoke` y `fault-check`.
