# Parche 805: caben más ventanas, se avisa cuando no cabe otra y las copias tienen presupuesto

Marcador: `SOMA_805_VENTANAS_DE_SOBRA`. Sale de revisar los límites del escritorio tras la medida del ThinkPad del autor, donde se
abrieron más de 30 aplicaciones a lo largo de una sesión.

## Qué pasaba

- **Como mucho 10 ventanas a la vista y 16 apartadas** (`HER_MAX_WINDOWS`, `HER_MINIMIZED_MAX`). Las pestañas de una pila cuentan
  como ventanas, así que con unas cuantas pilas se llegaba pronto.
- **Al no caber, no pasaba nada.** Abrir la undécima ventana, abrir la decimosexta Terminal o traer una apartada con el escritorio
  lleno no hacía nada y no lo decía: parecía que el sistema no respondía.
- **Las copias de las ventanas no tenían tope.** Cada ventana a la vista guarda una copia de su cuerpo para no pintarla si no
  cambia (519, 804): hasta unos 8 MiB a pantalla completa. Con más ventanas, ese gasto crece. En aarch64 el montón del núcleo es
  de 64 MiB fijos, y unas pocas copias grandes podían dejarlo sin sitio.

## Lo que cambia

- **Caben 24 ventanas a la vista y 32 apartadas.** El uso reciente (`HZ_MRU_MAX`) pasa a 64, para que quepan todas. Lo que se
  dimensiona con esos números (el selector de ventanas, las pestañas de las pilas, las esquinas, las copias) es pequeño. El
  selector cabe: 3 filas en 1920 de ancho y 4 en 1280×720.
- **Cuando no cabe, se dice:** «No caben más ventanas a la vista: aparta o cierra alguna», también al traer una apartada; y «No
  caben más Terminales (15): cierra alguna».
- **Presupuesto de las copias: un octavo de lo que puede crecer el montón.** En x86_64 eso es la mitad de la RAM, hasta 8 GiB.
  Queda en unos 62 MiB en el QEMU de 1 GiB, 1 GiB en el ThinkPad de 16 GiB y 8 MiB en aarch64. Se mira antes de reservar, tanto al
  guardar la copia en la recomposición como al ponerla de la pantalla (804). Sin sitio, esa ventana se pinta en cada recomposición,
  como sin copias: más lento, pero igual en pantalla.
- **`escritorio ventanas`** dice cuántas caben y cuánto ocupan las copias de su presupuesto (y cuántas veces no cupo una).

## Probado

- En QEMU, `make banco-escritorio` con 27 aperturas: 17 Terminales y 10 aplicaciones más. Quedan 24 ventanas a la vista, sin
  errores, y las copias ocupan 43 MiB de 62. Con 14 Terminales, antes del parche, solo se habrían abierto 10.
- `tests/test_ventanas_805.py`: los límites, los avisos y el presupuesto, mirado antes de reservar.
- `make pixeles-check` con las 33 aplicaciones.
