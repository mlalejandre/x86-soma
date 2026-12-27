# Parche 1242: el Macintosh IIci

<!-- SOMA_1242_MAC_IICI -->

Va encima del 1241. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

Entra el Macintosh IIci (1989): 68030 y 68882 a 25 MHz, color y ROM de 512 KB (`368CADFE`), la primera preparada para los 32 bits. Con él son diez.

## Cómo

- **El RBV.** En el IIci el segundo VIA no existe: lo hace otro chip, en `50F26000h`, con sus propios registros (dato, ranuras, avisos, monitor). Los avisos llevan los mismos bits,
  así que `mac_ii.c` los guarda en el mismo sitio y solo cambia cómo se leen (`rbv_l`, `rbv_e`). El de las ranuras no espera a un flanco: dura lo que dure la petición.
- **La memoria va en dos bancos**, a 0 y a 64 MB, de 4 MB cada uno. Los junta la ROM con la MMU.
- **La pantalla va en la tarjeta de SOMA**, en la ranura C, como si a la salida de vídeo de la placa no se le hubiera enchufado nada. Es lo que hacía quien quería ir más deprisa, y vale
  la misma tarjeta (y los tres monitores) del IIcx.
- La máquina anda al triple de reloj que un Plus (23,5 MHz; la ventana dice 25, que es lo que ponía la caja).
- Su ficha, con el sistema recomendado y su foto.

## Lo que no se ha podido ver

Lo mismo que en el 1241: sin su ROM aquí, no se ha visto arrancar un sistema. Se ha probado con la ROM propia, que ahora sabe también de este.

## Cómo se prueba

`test_mac_ii_1226` (el IIci, con sus dos bancos, el RBV, los avisos y el apagado), `test_mac_app_1224`, `test_fichas_1227` (26 fichas) y, en QEMU, `prueba_somamac_color_1226.py`.

## Archivos protegidos

No toca ninguno.
