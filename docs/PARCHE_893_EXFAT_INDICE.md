# Parche 893 — Buscar un nombre en una carpeta grande ya no la recorre: un índice por carpeta

<!-- SOMA_893_EXFAT_INDICE -->

Tercero de la serie de la búsqueda de ROM. Desde el 892, las carpetas ya están en memoria y buscar no lee del pendrive. Pero
buscar un nombre seguía **recorriendo la carpeta** hasta dar con él, y entera cuando no estaba, como pasa con las carátulas que no
existen.

Con miles de ROM en una carpeta, eso eran milisegundos de CPU por nombre, y seis nombres por ROM (la ROM y sus 5 posibles
carátulas). Además, durante ese tiempo el cerrojo de las unidades estaba tomado. La búsqueda seguía siendo **cuadrática**.

## El arreglo

- **Un índice por carpeta** (`exfat.c`, `dix_de`). La primera vez que se busca un nombre en una carpeta, se recorre una vez y se
  apunta de cada nombre:
  - un hash de 32 bits, sin distinguir mayúsculas, con la tabla del volumen;
  - dónde empieza su juego de entradas.

  Las búsquedas siguientes miran solo los nombres con ese hash, comprueban el nombre entero y contestan. Un nombre que no está se
  contesta sin mirar nada más.
- **Hasta 64 carpetas** con índice por volumen; la menos usada sale. Cada nombre ocupa unos 24 bytes: 15.000 ROM, menos de
  medio MiB.
- **Siempre al día:**
  - crear o borrar en cualquier carpeta deja todos los índices sin valor, y la siguiente búsqueda los rehace (una vuelta a la
    carpeta, ya en memoria). Renombrar y las carpetas nuevas pasan por ahí.
  - Cambiar el tamaño o la fecha de un archivo no mueve sus entradas, así que el índice sigue valiendo.
  - Si al comprobar un nombre las entradas no cuadran con el índice, se busca como antes y el índice se rehace.
- **Sin memoria para el índice**, se busca como antes.

**La búsqueda de ROM ya no duerme tras cada ROM.** Descansaba 2 ms tras cada ROM nueva (15.000 ROM: más de medio minuto solo
durmiendo) y 1 ms cada 8 ya conocidas. Con el cerrojo que pasa el turno (891), y el hilo de la búsqueda en prioridad de fondo,
basta con ceder cuando vence la rodaja y descansar 1 ms cada 32 ROM nuevas (cada 64 conocidas).

`planificador usb cuentas` dice cuántos nombres se contestaron por índice y cuántos índices se hicieron.

## Medido (QEMU)

`tests/prueba_lectura_usb_890.py` (3.000 ROM en una carpeta; por ROM, el tamaño, la cabecera y 5 carátulas):

| | 890 | 892 | **893** |
|---|---|---|---|
| por ROM | 413 ms | 46 ms | **0,3 ms** |
| las carátulas de una ROM | 344 ms | 37 ms | **0,0 ms** |
| lo más que la búsqueda tiene el cerrojo de las unidades | 161 ms | 15 ms | **7,6 ms** |

`tests/prueba_buscar_roms_893.py` (nueva): una búsqueda de verdad («Buscar ROM», con `megadrive roms buscar`) de 3.000 ROM de
Mega Drive con cabecera válida y una carátula al lado de una de cada diez, en `MODELOS/roms/megadrive`:

- la lista con las 3.000, en **2,5 s** de reloj (0,8 ms por ROM);
- 27 índices de carpeta hechos y 1,1 millones de nombres contestados por índice. La prueba repite la búsqueda hasta 40 veces,
  y cada vez se miran otra vez las ROM ya conocidas;
- el escritorio: ninguna vuelta de 100 ms o más (958 vueltas); la recomposición más lenta, 8 ms. Ningún hilo interactivo
  esperó el cerrojo de las unidades.

Con el 892, la misma prueba no terminó en 40 minutos, porque las 39 búsquedas repetidas recorrían las carpetas.

## Pruebas

- `test_exfat_indice_893` (nuevo, en `make test`): una carpeta de 5.000 ROM con carátula en una de cada tres.
  - Buscar el tamaño y las 5 carátulas de 1.000 de ellas da las mismas respuestas con índice y sin él: 0,05 s frente a 65 s
    (con ASan).
  - Distingue sin mayúsculas, como antes.
  - Coherencia: 4.000 operaciones al azar (crear, reescribir, borrar y renombrar) en dos carpetas, comparando siempre con una
    copia en memoria. Se hace con índice y sin él, y montando de nuevo.
  - Si crear no dejara los índices sin valor, fallarían 3 comprobaciones.
- `tests/prueba_buscar_roms_893.py [imagen] [ROM] [límite en s]` (QEMU, unos 6 minutos), con estas condiciones:
  - la lista tiene todas las ROM;
  - la búsqueda tarda menos del límite (240 s por defecto);
  - ningún hilo interactivo espera el cerrojo de las unidades más de 100 ms.
- `test_exfat_bloques_892`, `test_exfat_267` y `test_exfat_cadena_535` siguen bien.
