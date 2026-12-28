# Parche 1293: las fichas de los PC, con esquema del chip, juegos y mas preguntas

<!-- SOMA_1293_FICHAS_PC -->

Va encima del 1292. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que hay

Las fichas de los seis PC (8086, 286, 386, 486, Pentium y MMX) tienen dos hojas mas:

- **Esquema**: el chip por dentro, dibujado por SOMA, sin Internet. Se pulsa una pieza y se lee que hace. «El viaje de una instruccion» va encendiendo las piezas paso a paso (tambien con Intro). El 8086 lleva ademas sus 40 patillas.
  Debajo, el esquema tecnico completo de Wikimedia Commons, con su autor y su licencia (en ingles; la primera vez hace falta Internet).
- **Juegos**: unos quince por ordenador, con su anno, su genero y por que se recuerdan, y como se jugaba en cada uno. **No es una clasificacion medida**: nadie llevo la cuenta por procesador, y la ficha lo dice.

Y en las que habia: mas curiosidades, fotos del silicio, datos de fabricacion y patillas, y **seis preguntas** en «¿Y tu, que dices?», con la nota al final.

## Como se amplia

Todo sigue en `src/apps/maq_fichas.txt`. Las lineas nuevas (B, U, W, P, w, J y G) estan explicadas al principio. Los Mac y los Apple no tienen esas hojas todavia: salen solas en cuanto su ficha tenga lineas B o G.
`mfi_mal` avisa si dos piezas se pisan, si un cable une dos que no estan enfrente o si un paso no enciende nada.

## De donde sale cada cosa

Esquemas: Intel 8086 block scheme (Harkonnen2), Intel i80286 arch, 80386DX arch, 80486DX2 arch, Intel Pentium arch e Intel Pentium MMX arch (Appaloosa). Silicio: Pdesousa359, Pauli Rautakorpi, Matt Britt y Matt Gibbs. Autores y licencias, mirados en Commons.
Los PNG con fondo transparente se ponen sobre blanco; de un SVG se pide el PNG que da Commons.

## Sin probar

Bajar los esquemas de verdad desde Wikimedia: aqui no hay salida a esa direccion.

## Pruebas

`test_fichas_1227`: las hojas nuevas en los seis, a varios tamannos y en las dos ventanas, elegir piezas, el viaje entero, las seis preguntas y la nota.

## Archivos protegidos

No toca ninguno.
