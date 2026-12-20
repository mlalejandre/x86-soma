# Parche 924: abrir más ventanas de una aplicación desde los docks (SOMA_924_INSTANCIAS)

Petición: «con la actualización no puedo abrir más de una instancia de cada aplicación, por ejemplo una sola terminal; que se
puedan abrir y seleccionar las que quiera».

## Lo que pasaba

Desde el panel de SOMA siempre se podía abrir otra Terminal, pero desde los docks no: el de abajo trae la ventana que ya está (y
abrir otra quedaba escondido en su clic derecho, «Nueva ventana») y el de arriba (921) solo elige entre las abiertas.

## Ahora

- **Dock de arriba**: al pasar el ratón por el icono sale, como antes, una tarjeta con la miniatura de cada ventana (un clic la
  pone delante) y, al final, una tarjeta **«Nueva»** (un + grande) que abre otra ventana de esa aplicación. Sale también con una
  sola ventana abierta.
- **Dock de abajo**: el primer clic en un lanzador trae su ventana, como siempre; **otro clic con esa ventana ya delante abre
  otra**. El clic derecho sigue teniendo «Nueva ventana».

Vale para las aplicaciones que pueden tener varias ventanas: Terminal (hasta 15), Bloc de notas, Imágenes, PDF, Archivos, Paint y
Programar. Las demás tienen una sola ventana (el Navegador, con pestañas): en ellas los docks hacen lo de siempre.

## Pruebas

`tests/prueba_instancias_924.py` (QEMU): con dos Terminales, la vista previa del dock de arriba enseña «Nueva» y un clic abre la
tercera; un clic en Terminal del dock de abajo, con una ya delante, abre la cuarta. Se cuentan con `escritorio ventanas`: 4.
