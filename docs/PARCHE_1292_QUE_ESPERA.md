# Parche 1292: la consulta del monitor en la Cirrus, y un informe que dice a que puerto se llama

<!-- SOMA_1292_QUE_ESPERA -->

Va encima del 1291. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

Con el 1291, el autor ha puesto en Windows 95 el controlador de la Cirrus con 256 colores: la pantalla se pone y se dibuja, pero Windows se queda parado despues de la melodia de inicio, sin puntero ni reloj. Con la VGA arranca.
Los informes dicen que no hay nada dando vueltas: todos los hilos esperan, y un controlador de 16 bits (selector 1827) hace dos accesos a puertos, cientos de veces, cada pocos segundos. El informe no decia a que puerto.

## Que cambia

- **La consulta del monitor (DDC)**: el registro SR8 de la Cirrus lleva los dos hilos por los que se le pregunta al monitor quien es. Se leia lo escrito tal cual, y los dos bits de lectura (el 2, el reloj, y el 7, el dato) no seguian a los de escritura (el 0 y el 1).
  Sin monitor que conteste, un hilo suelto se lee como se pone. Si un controlador esperaba a ver subir el reloj, no lo veia nunca. **Es una sospecha, no esta comprobado que sea la causa.**
- **El informe** (`abrir somapc informe`) dice, de cada fallo de proteccion del anillo 3: la instruccion, DX, AX, las dos primeras palabras de la pila y el hilo. Con eso se ve a que puerto llama un controlador de Windows cuando Windows se lo vigila.

## Pruebas

`tests/test_pc_colores_win_1291.c` comprueba ademas los hilos del monitor. Las demas, igual que antes.

## Archivos protegidos

No toca ninguno.
