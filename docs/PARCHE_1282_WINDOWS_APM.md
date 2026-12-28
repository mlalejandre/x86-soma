# Parche 1282: Windows 95 y la gestion de energia

<!-- SOMA_1282_WINDOWS_APM -->

Va encima del 1281. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

Windows 95 se quedaba parado en su primer inicio en el 486, el Pentium y el Pentium MMX, con el escritorio y la barra de tareas a medio pintar; y Windows 3.1, en el 486, con el Administrador de programas
en pantalla. Los informes del autor ensenan los dos igual: dentro del nucleo de Windows, dando vueltas, con el reloj en marcha y el disco quieto.

Esos tres modelos son los que tienen gestion de energia (APM, desde el parche 1270). Windows 95 la encuentra durante la deteccion de equipos y desde entonces llama a la BIOS por su puerta de 32 bits.
La BIOS de SOMA PC solo atendia esa puerta si el segmento de codigo empezaba justo en F0000h. Un sistema con paginas la ve en otra direccion: Windows 95, en C00F0000h. Alli la orden interna de la BIOS se
tomaba por una instruccion desconocida y la llamada acababa en un fallo del procesador en vez de en una respuesta.

El fallo se ha reproducido con una prueba que llama como lo hace Windows 95 (modo protegido, paginas y la BIOS en C00F0000h). **No se ha podido comprobar con Windows 95 mismo**, que no se incluye ni se descarga: eso queda para el autor.

## Que cambia

- La orden de descansar (05h), llamada por la puerta con los avisos cortados, vuelve enseguida sin abrirlos.
- La BIOS atiende sus ordenes si la instruccion esta de verdad en su memoria, miren desde donde miren: deciden las paginas (`en_bios`, en `pc_cpu.c`). Fuera de la ROM, esa orden sigue sin existir.
- `abrir somapc informe` sirve ahora tambien con Windows, Linux o BSD en marcha:
  - ensena el codigo y la pila siguiendo las paginas, sin tocar nada;
  - *Sitios*: por donde ha pasado el procesador en el ultimo segundo (una `v` es la maquina virtual de DOS; una `z`, dormido);
  - *Fallos*: los ultimos fallos del procesador que cuentan;
  - *Energia*: las ultimas ordenes de gestion de energia y su respuesta;
  - *INT*: ya no la llenan los avisos del reloj;
  - y se guarda todo en Mi unidad, en la carpeta `SOMA PC informe`, con lo que Windows 95 apunta en C: (`BOOTLOG.TXT`, `DETLOG.TXT`, `DETCRASH.LOG`, `SETUPLOG.TXT`).
- `abrir somapc caja`: la caja negra. Lo ultimo que el sistema ha hablado con cada aparato (teclado y raton, disco, CD, disquetes, sonido, PCI y los demas puertos) y los avisos recibidos, con el tiempo que hace. Si un sistema se queda esperando, ahi se ve a quien.
- `abrir somapc arranque`: las ultimas 25 lineas de `C:\BOOTLOG.TXT`, lo que Windows 95 apunta al arrancar con F8 y *Logged*.

## Pruebas

`tests/test_pc_apm_1270.c`: la llamada como Windows 95 fallaba antes y contesta ahora, y el informe con paginas ensena el codigo; y la caja negra. NetBSD arranca igual en el Pentium MMX y su informe sale completo.

## Archivos protegidos

No toca ninguno.
