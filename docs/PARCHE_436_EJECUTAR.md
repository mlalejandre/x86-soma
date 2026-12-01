# Parche 436 · Los programas .py, .c y .js se ejecutan con doble clic

**Hace falta `make`.** Requiere el 364.

## Antes

En Archivos, un `.py`, un `.c` o un `.js` eran «Texto»: el doble clic los abría en el Bloc de notas y para ejecutarlos había
que abrir SOMA Studio, cargar el archivo y pulsar Ejecutar (o escribir `python archivo.py` en el Terminal).

## Ahora (`src/apps/fm.c`)

* **Doble clic o Intro → Ejecutar.** El archivo se abre en SOMA Studio (su ventana, si ya estaba abierto) y se ejecuta como con
  el botón Ejecutar: Python con `python`, C con `cc -run` (TinyCC) y JavaScript con `js`, en ring 3. Lo que imprime sale en el
  panel **Salida** de Studio, con el tiempo que tarda, y si pide algo por teclado se escribe allí mismo.
* **Botón derecho** sobre uno de esos archivos:
  - **Ejecutar** (Intro),
  - **Abrir con el editor de código** (SOMA Studio, sin ejecutar),
  - **Abrir con el Bloc de notas**,
  - y el resto del menú de siempre (cortar, copiar, renombrar, eliminar...).
* Si ya hay un programa en marcha, Archivos lo dice y no lanza otro (se para con Esc o con Parar en el panel Salida).
* Funciona en `/usuario`, en los archivos del sistema y en BIGFS (de BIGFS se ejecuta una copia temporal, como ya se hacía al
  abrirlos).
* Orden nueva **`archivos [carpeta]`**: abre Archivos en esa carpeta (sin carpeta, en `/usuario`). La usan las pruebas y le sirve
  al agente.

## Prueba

En QEMU con un pendrive de cuatro particiones (`/usuario/Proyectos/hola.py` y `cuenta.c`):

* `archivos /usuario/Proyectos` abre Archivos en Proyectos;
* Intro sobre `hola.py`: se abre en Studio y el panel Salida enseña `Hola desde SOMA 0..2` y `suma: 5050` («terminó en 0,1 s»);
* botón derecho sobre `cuenta.c`: sale el menú con Ejecutar, Abrir con el editor de código y Abrir con el Bloc de notas;
  Ejecutar lo compila y lo corre: `C dice: 55` («terminó en 0,5 s»).

`make ci` y `make ARCH=x86_64 WERROR=1` pasan.
