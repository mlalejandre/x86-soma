# Parche 1230: menos esperas y nada de memoria de más en SOMA PC, SOMA MAC y las fichas

<!-- SOMA_1230_FICHAS_LIGERAS -->

Va encima del 1229. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Segundo de la serie de estabilidad.

## La carpeta compartida (S:)

- **Un programa de DOS podía llenar el pendrive.** Colocarse muy lejos en un archivo y escribir un byte es legal, y SOMA rellenaba el hueco de 512 en 512 bytes: con el byte 2.000 millones, cuatro millones de escrituras y dos gigas ocupados. Ahora el hueco se rellena de 64 en 64 KB, solo si cabe, y no pasa de 64 MB; si no, DOS recibe «disco lleno».
- **Cambiar el final de un archivo lo escribía entero.** El último sector de un archivo casi nunca está completo, y para tocarlo se leía y se volvía a escribir todo: con uno de 20 MB, 20 MB por cada cambio, y si se iba la luz a medias se perdía. `exfat_pwrite` admite ahora que el último sector vaya a medias, y se escribe solo ese.

## Las fichas

- Reducir una foto no cedía la CPU: ahora lo hace cada 16 líneas. Bajarlas es trabajo de fondo.
- Al cerrar las fichas, sus fotos salen de la memoria (hasta unos 22 MB). En Mi unidad siguen.

## Lo demás

- La lista de juegos se busca en su propio hilo: el escritorio no espera a recorrer `C:`. Se lee aparte y se cambia de golpe, así que empezar a jugar mientras se busca no puede arrancar otro juego.
- La carpeta de las ROM se miraba en el pendrive cada segundo para siempre, desde la primera vez que se abría SOMA MAC. Ahora, solo mientras su ventana se usa.

## Pruebas

`test_pc_red_1205` (el hueco, el límite y cuántos sectores se escriben al cambiar el final: con el código de antes falla), `test_minero_416` (medio sector solo vale al final del archivo). En QEMU, 20 vueltas de encender, usar y apagar los dos a la vez: la memoria vuelve a su sitio y el montículo queda íntegro.

## Archivos protegidos

No toca ninguno.
