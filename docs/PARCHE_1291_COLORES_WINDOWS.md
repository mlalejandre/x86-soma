# Parche 1291: un solo puntero en Windows, y sitio para los 256 colores

<!-- SOMA_1291_COLORES_WINDOWS -->

Va encima del 1290. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Que pasaba

Con el 1290, el autor ha visto Windows 95 y Windows 3.11 en marcha, pero con dos punteros, el de SOMA y el de Windows, y solo 16 colores.

- **Los dos punteros eran un fallo del 1290.** SOMA esconde el suyo cuando el PC tiene graficos, y lo sabia por el modo que habia puesto la BIOS. Desde el 1290, Windows lo pone por los puertos y la BIOS cree que sigue en texto. Por lo mismo contaba mal lo que mide la pantalla y los dos iban por sitios distintos.
- **Los 16 colores** son los del controlador que Windows pone cuando no elige otro. Pero, al cambiarlo, el modo de 256 colores se pide a la BIOS desde donde el 1290 contestaba que no a todos los modos altos.

## Que cambia

- SOMA mira los registros de la grafica para saber si hay graficos y cuanto miden (`pcv_talla`), y no el numero del modo: esconde su puntero y lleva el de Windows a su sitio.
- La BIOS pone los modos de la Cirrus y los VESA por los puertos cuando los vigila Windows: 256 colores, 32.768, 65.536 y 16 millones, hasta 1280 x 1024 segun la memoria.
- Tambien 800 x 600 con 16 colores (6Ah, 58h y VESA 102h, este ultimo ya estaba sin vigilar).
- La Sound Blaster 16 entiende las ordenes 45h y 47h: seguir sonando despues de haber pedido parar al final del bloque.

## Como se ponen los colores

- **Windows 95**: Display Properties, *Settings*, *Advanced Properties*, *Adapter*, *Change*, *Show all devices*, *Cirrus Logic*, y la *5446 PCI* si esta; si no, *Cirrus Logic*. Pide el CD o los archivos de Windows.
- **Windows 3.11**: Windows Setup, *Options*, *Change System Settings*, *Display*, «Super VGA (640x480, 256 colors)».

## Pruebas

- `tests/test_pc_colores_win_1291.c`, en tres ordenadores: nueve modos de la Cirrus y siete VESA puestos con los puertos vigilados dejan los mismos registros, colores, tamano y datos de la BIOS que sin vigilar, la pantalla limpia, y se vuelve al texto. El raton ve los graficos puestos por los puertos con la BIOS en texto.
- Las del 1290, el puntero (1267), el raton, la VGA, la SVGA, la Cirrus y la Sound Blaster, igual que antes.

**Sin comprobar con los controladores de Windows**, que los pone el autor.

## Archivos protegidos

No toca ninguno.
