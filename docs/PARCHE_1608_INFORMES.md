# Parche 1608: los informes llegan al pendrive, con una sola orden

<!-- SOMA_1608_INFORMES -->

Va encima del 1607. Corrige el 1600 y el 1601 antes de usarlos en el portátil.

## Qué estaba mal

- **`GRAFICA.TXT` y `BANCO.TXT` no se habrían guardado en el pendrive.** SOMA solo sabe reescribir archivos que ya existan en la partición de arranque, y nadie creaba esos dos. En QEMU no se veía porque las pruebas no arrancaban de un pendrive.
- **El banco no habría empezado**: pide que no haya ventanas abiertas, y en el portátil la orden se escribe en la Terminal, que es una ventana.
- **No se habría visto cuándo acaba**: al terminar cierra todas las ventanas, y con ellas el mensaje.

## Qué cambia

- `construyeimagen.py --grabar` y `ejecutar.py` dejan en la unidad SOMA los huecos `BANCO.TXT` y `GRAFICA.TXT`. Además, SOMA guarda una copia en la unidad USUARIO, que también se ve desde el Mac. Si la partición de arranque no trae los huecos, esa es la que queda.
- El banco admite que esté abierta la Terminal, y la cierra él. Con cualquier otra ventana sigue sin empezar.
- Al empezar y al acabar sale un aviso en pantalla.
- Orden nueva:

```
escritorio banco compara
```

Tarda unos cuatro minutos y lo hace todo: pasa las siete escenas sin los cambios del 1605 y el 1606, las repite con ellos, lee la gráfica y lo guarda. Deja los ajustes como estaban.

La parte del 1607 no se puede quitar desde la orden, así que está en las dos pasadas.

## Pruebas

- `tests/test_informes_1608.py`: todo informe que el código guarda en la partición de arranque tiene su hueco en la imagen. Si alguien añade otro y se olvida, falla.
- `tests/prueba_informes_1608.py`, en QEMU, seis minutos: arranca con UEFI desde una imagen de pendrive hecha con el código de `construyeimagen.py`, abre la Terminal, pide `escritorio banco compara` y, con la máquina apagada, lee los dos archivos en la imagen. También con un pendrive sin los huecos.
