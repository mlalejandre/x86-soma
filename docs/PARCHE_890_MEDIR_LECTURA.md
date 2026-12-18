# Parche 890 — Medir lo que cuesta leer del pendrive

<!-- SOMA_890_MEDIR_LECTURA -->

En el ThinkPad el sistema va a trompicones cada vez que se lee mucho del pendrive, sobre todo al buscar las ROM en la Juegoteca.
El 868 y el 882 arreglaron las escrituras; las lecturas no se habían medido. Este parche no cambia nada de cómo se lee: añade
la medida, para tener la cifra de partida en el portátil antes de los arreglos.

## Las órdenes

```
planificador lectura
planificador lectura /modelos/roms 300
planificador usb cuentas
planificador usb cuentas cero
```

**`planificador lectura [carpeta] [archivos]`** (por defecto `/modelos/roms`, o `/usuario/roms`, y 200 archivos):

- Un hilo de fondo, como el de «Buscar ROM», lista la carpeta igual que la Juegoteca (dos veces: contar y leer).
- De una muestra de archivos repartida por toda la lista, hace lo mismo que «Buscar ROM» con cada ROM nueva: mira su tamaño, lee
  su cabecera y busca las 5 carátulas que podría tener al lado (`.png`, `.jpg`, `.jpeg`, `.webp`, `.gif`). Con una ROM ya
  conocida solo se buscan las carátulas.
- A la vez, un hilo interactivo duerme 3 ms una y otra vez y mide cuánto llega tarde, como en el 868. Otro hilo interactivo toca
  Mi unidad cada 100 ms, como hace el escritorio al pintar una carátula, y mide cuánto tarda.
- Si la muestra pasa de 2 minutos, se corta (en el portátil, cada archivo puede costar segundos).

Lo que dice:

- lo que tarda listar y cuántas lecturas USB hace;
- por archivo: la media (la ROM por un lado y las carátulas por otro), la máxima y cuántas lecturas USB cuesta;
- cuánto tardaría la carpeta entera con ROM nuevas y con ROM ya conocidas;
- lo que tarda el hilo que toca Mi unidad y el retraso del que duerme 3 ms;
- las cuentas del pendrive: órdenes, sectores y tiempo esperando al pendrive (la media y la orden más larga);
- los dos cerrojos: el de las unidades (Mi unidad y `/modelos`, un archivo a la vez) y el del pendrive (las unidades y el disco
  del sistema). De cada uno, cuánto se tiene como mucho y quién lo tiene. Y cuánto esperan los hilos interactivos, con el nombre
  del que más esperó.

Las cuentas se ponen a cero al empezar.

**`planificador usb cuentas [cero]`**: las mismas cuentas del pendrive y de los cerrojos, desde el arranque o desde el último `cero`.
Sirve para medir cualquier cosa de verdad:

1. `planificador usb cuentas cero`;
2. en la Juegoteca, «Buscar ROM»;
3. `planificador usb cuentas`.

## Lo que ya dice en QEMU

Con 3.000 ROM en `/modelos/roms` (nombres de unas 40 letras; la carpeta ocupa unos 950 sectores) y una muestra de 60:

| | |
|---|---|
| listar la carpeta | 136 ms, 1.905 lecturas USB |
| cada ROM, como «Buscar ROM» | 413 ms de media (69 la ROM, 344 las carátulas): **5.705 lecturas USB** |
| la carpeta entera | unos 20 minutos con ROM nuevas; unos 17 con ROM ya conocidas |
| un hilo interactivo que toca Mi unidad | 290 ms de media, **553 ms** como mucho |
| el cerrojo de las unidades | lo tiene la búsqueda hasta 161 ms seguidos |

Es lo que se veía leyendo el código:

- exFAT solo guarda en memoria un sector de carpeta. Buscar un nombre recorre la carpeta desde el principio, sector a sector, y
  cada sector es una orden USB entera.
- Una búsqueda que falla (las carátulas que no existen) lee la carpeta **entera**: 5 por ROM, unas 4.750 lecturas, y la ROM
  otras 950.
- Mientras tanto, el cerrojo de las unidades no se suelta, y el escritorio espera aunque solo quiera tocar otro archivo.

En el portátil, cada orden USB cuesta bastante más que en QEMU (0,1 ms aquí). La cifra que importa es la del ThinkPad.

## En el ThinkPad

Con la carpeta de ROM de verdad, apuntar la salida de:

```
planificador lectura /modelos/roms 200
```

Y la de una búsqueda de verdad:

```
planificador usb cuentas cero
```

(«Buscar ROM» en la Juegoteca, esperar a que acabe o cortarla)

```
planificador usb cuentas
escritorio latencia
```

## Cómo está hecho

- `xhci.c`: `struct xhci_msc_cuentas` (`xhci.h`). Cada lectura, escritura y vaciado de caché cuenta sus sectores y su tiempo con
  el TSC: la orden SCSI entera y, al leer, la copia desde el búfer del controlador. Cuenta también la espera en `msc_toma`. Las
  cuentas se apuntan con el cerrojo del pendrive tomado; la espera, con operaciones atómicas.
- `usbdisk.c`: `cl_toma`/`cl_suelta` sustituyen a `kmutex_lock`/`kmutex_unlock` en los dos cerrojos (`struct usbdisk_cerrojo`,
  `usbdisk.h`). Apuntan cuánto se espera y cuánto se tiene. Las tomas anidadas no cuentan. El propio cerrojo protege las cuentas.
- `medida_us.h` (x86_64): el TSC y su paso a microsegundos. `medida_es.h` (puro): suma, media, máximo, el reparto de la muestra,
  lo que costaría todo y los ms con una decimal.
- `shell_sistema.c`: las órdenes, solo en x86_64 (el pendrive por xHCI). En aarch64 lo dicen.

Medir cuesta dos lecturas del TSC por orden USB: nada al lado de la orden.

## Pruebas

- `test_medida_es_890` (en `make test`): suma, media y máximo; el reparto de la muestra (3.000 y 5.000 archivos); lo que costaría
  todo, sin desbordar con tiempos en ciclos; y los ms, sin salirse del búfer.
- `tests/prueba_lectura_usb_890.py [imagen] [ROM]` (QEMU, unos 3 minutos): prepara un pendrive de SOMA con 3.000 ROM en
  `MODELOS/roms` y comprueba que la medida sale entera y cuadra. La carpeta tiene 3.000 archivos; listar lee al menos la carpeta
  dos veces; se mira la muestra; cada archivo cuesta lecturas USB; y salen las cuentas de los cerrojos y `planificador usb
  cuentas`. No pone límites de tiempo: es la medida de partida. Deja la salida en `build/tests/prueba_lectura_usb_890.log`.
- `tests/prueba_usb_fluido_868.py`: sigue bien con los contadores.
