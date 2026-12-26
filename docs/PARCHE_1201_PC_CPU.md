# Parche 1201: el procesador de SOMA PC

<!-- SOMA_1201_PC_CPU -->

Primera pieza de SOMA PC, el ordenador con MS-DOS dentro de SOMA. El plan entero está en [SOMA_PC.md](SOMA_PC.md). Este parche no
cambia nada que se vea: añade el procesador y sus pruebas.

## Qué hace

`src/apps/pc_cpu.c` es un procesador x86 en modo real: 8086, 186, 286 y 386 (con lo que añadió el 486 fuera del modo protegido), elegido con el
nivel. Tiene ya los registros, los operandos y las direcciones de 32 bits, los segmentos con base y límite, las excepciones y una TLB. El modo
protegido llega en la fase 3 sin rehacer lo de ahora.

## Cómo se ha comprobado

Con las capturas de un **386EX de verdad** (SingleStepTests/80386, de Daniel Balsom, licencia MIT): 941 archivos, 1.758.700 casos con el
estado antes y después de cada instrucción. `tools/pc_prueba_cpu.py` los baja y los compara:

- iguales: **1.758.557** (99,992 %);
- distintos: **143**, y se sabe por qué: lecturas de un puerto donde no hay nada (el bus flota), la errata de IDIV de 8 bits del 386 con el cociente
  +128, los registros que quedan a medias cuando falta la pila en POPA y PUSHAD, AAM 0 (el 386 toca las banderas antes de la falta) y unos pocos casos
  en los que la propia instrucción se pisa o acaba en el límite del segmento.

De ahí salieron detalles que no están en los manuales y que se han copiado del chip: el acarreo de los desplazamientos de un byte por 16 y 24,
los SHLD y SHRD de 16 bits con más de 16, la escala de un SIB sin índice (va a la base) y la mitad de arriba de ESP en POPAD.

En `make test` va una muestra con al menos un caso de cada instrucción y tamaño (`tests/pc_cpu_386_1201.dat`, 1.646 casos), lo que
distingue a un 8086 de un 386, las interrupciones, HLT, los REP a trozos, la falta triple y código al azar en los seis niveles con ASan y UBSan.

## Lo que falta

- Los ciclos: cada instrucción cuenta uno. La velocidad de cada perfil se regula en instrucciones por milisegundo.
- Del 8086 se han comprobado sus diferencias conocidas, no contra un chip real.
