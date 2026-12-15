# Parche 835: tu colección en físico

Marca: `SOMA_835_FISICO`.

## Lo que cambia

La Juegoteca distingue los juegos que **tienes en físico** (cartucho, CD, caja) de los que solo tienes en ROM.

- **En la ficha de cada juego**, junto a Favorito y Estado, hay un botón nuevo, **«En físico»**. Al marcarlo aparecen, si
  quieres rellenarlos:
  - **Comprado el**: la fecha de compra, como 15/03/1993, 15-3-93 o 1993-03-15;
  - **por**: el precio, como 49,95 o «49,95 €».

  Se guardan al pulsar Intro, al pasar al otro campo (Tab), al salir de la ficha o al pulsar en otro sitio. Lo que no se
  entiende (una fecha imposible, un precio raro) se avisa y se queda como estaba.
- **En la lista**, al lado de «Tengo», hay otro filtro, **«En físico»**, que enseña solo esos juegos.
  - Arriba sale una franja con la cuenta: «EN FÍSICO · 23 juegos · 1.234,50 € en total (de 20 con precio)».
  - Cada tarjeta de un juego en físico lleva la etiqueta **FÍSICO**.
- **Por órdenes**:
  - `megadrive fisico <juego>` lo marca;
  - `megadrive fisico <juego>: 15/03/1993 49,95` lo marca con su fecha y su precio (vale solo una de las dos cosas);
  - `megadrive fisico <juego>: no` lo quita;
  - `megadrive juegoteca fisico` los lista, con su precio.

## Cómo

- **Los datos** van en `struct jt_mio` (`juegoteca.c`): `fisico`, `compra` (AAAAMMDD) y `precio` (en céntimos; -1 = sin
  precio).
- **Se guardan en su propio archivo**, `/etc/juegoteca_fisico.txt` (`SOMA-JUEGOTECA-FISICO 1`, una línea por juego: clave, fecha
  y precio). `/etc/juegoteca.txt` sigue con su formato de siempre, así que una versión anterior de SOMA lo lee igual.
- Al leerlo se comprueba todo, como cualquier archivo de configuración: una fecha imposible queda en «sin fecha» y un precio
  negativo, en «sin precio».
- **Fechas y precios** se leen y se escriben como en España con `jt_fecha_lee/txt` y `jt_precio_lee/txt`: «15/03/1993»,
  «1.234,50 €».

## Pruebas

- `tests/test_juegoteca_696.c` (en `make test`) comprueba:
  - fechas en tres formatos, el año bisiesto y las fechas imposibles;
  - precios con coma, con punto, con «€» o «EUR», y los que no valen;
  - los textos escritos;
  - el archivo de ida y vuelta, y que `juegoteca.txt` no cambia;
  - que leer no marca la colección como cambiada;
  - archivos rotos.
- `tests/test_fisico_835.py` (10 comprobaciones de fuente).
