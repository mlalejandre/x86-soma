# Parche 742: buscar ROM poco a poco, sin parar el sistema y sin perder lo encontrado

Marcador: `SOMA_742_BUSCA_POCO_A_POCO`.

## El fallo

«Buscar ROM nuevas» recorría todas las carpetas y pendrives y no incorporaba nada hasta acabar:

- con unos miles de ROM parecía colgado;
- leer el pendrive sin parar dejaba el sistema a un cuadro por segundo;
- si la búsqueda se cortaba, se perdía todo lo encontrado y la siguiente empezaba de cero.

## El arreglo

- **Lo encontrado entra según se encuentra.** Cada segundo, la ventana mete en la biblioteca las ROM y carátulas nuevas que el
  hilo ha encontrado (`lib_incorpora`). Cada 10 segundos las apunta en la lista (`/etc/juegoteca_roms.txt`). Si la búsqueda
  se corta, lo encontrado se queda.
- **Las que ya tenías no se leen otra vez.** Al empezar se copia la biblioteca, con un índice por hash (`lib_conocidas`).
  Una ROM con la misma ruta y el mismo tamaño se toma de ahí, sin abrir el archivo para mirar su cabecera. Volver a buscar
  después de un corte va rápido hasta llegar a lo nuevo: 6.000 ROM conocidas en 0,09 s en las pruebas, con ASan.
- **Sin acaparar el pendrive ni la CPU.**
  - El hilo de la búsqueda va con prioridad de fondo, así que la ventana y el sonido van antes.
  - Descansa 2 ms tras leer cada ROM nueva, y 1 ms cada 8 conocidas.
- **Se ve cuánto lleva:** la barra lateral pone «Buscando tus ROM… N».
- Al acabar, la lista entera sustituye a la de antes, como hasta ahora: las ROM que ya no están salen de la biblioteca.

Detalles:

- El hilo llena cada entrada antes de contarla (`lib_cuenta`, con orden de liberación). La ventana lee el contador y solo toca
  lo ya contado.
- La copia de la biblioteca se hace en el hilo de la ventana, al empezar. El hilo de la búsqueda solo la lee.

## Pruebas

`test_mdapp_372` (+5):

- las 6.000 ROM de la lista quedan apuntadas al empezar;
- se reconocen sin abrir los archivos, que en las pruebas no existen;
- con otro tamaño ya no cuentan como la misma ROM;
- no se incorpora nada repetido;
- una ROM nueva entra en la biblioteca mientras se busca.
