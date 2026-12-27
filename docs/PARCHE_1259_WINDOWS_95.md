# Parche 1259: Windows 95 se quedaba a rayas al arrancar

<!-- SOMA_1259_WINDOWS_95 -->

Va encima del 1258. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué pasaba

El autor instaló Windows 95 OSR2 en el Pentium y, al arrancar, la pantalla se quedaba a rayas azules. Eran dos cosas a la vez. Se vieron en el informe (`abrir somapc informe`) y en el texto (`abrir somapc texto`) que mandó.

- **Las nubes salían como rayas.** Mientras Windows enseña su logotipo, DOS sigue escribiendo texto por detrás. SOMA PC pintaba ese texto con los colores del logotipo. Ahora, con 256 colores, se pinta siempre la memoria de los gráficos.
- **Windows se colgaba.** El procesador estaba en `0000:0053`: se había ido a la tabla de vectores, que no es un programa. En la pila estaba la llamada: una interrupción cuyo vector estaba vacío. El BIOS de SOMA PC dejaba vacíos del 67h al 6Fh y del 78h en adelante, y en un PC de verdad esos contestan. Ahora también aquí. Siguen vacíos los del 60h al 66h, que son para los programas, y el 79h.

Lo segundo es lo más probable, pero **no está confirmado**: el informe dice que fue una interrupción, no cuál. La sospechosa es la 68h, por la que Windows pregunta si hay un depurador.

## Para la próxima vez

El informe dice ahora:

- si el programa se ha ido a la tabla de vectores, desde dónde y con qué interrupción;
- las últimas dieciséis interrupciones que ha pedido el programa;
- los registros de la tarjeta gráfica.

## Comprobado

- `test_pc_vga_1206`: el logotipo con texto por detrás, los vectores y el informe de un salto a la nada.
- **Sin comprobar**: con Windows 95. Aquí no lo hay: lo tiene que probar el autor, con la misma instalación.

## Archivos protegidos

No toca ninguno.
