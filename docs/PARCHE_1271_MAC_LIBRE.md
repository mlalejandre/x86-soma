# Parche 1271: Un Unix libre arranca en nueve Mac de SOMA MAC

<!-- SOMA_1271_MAC_LIBRE -->

Va encima del 1270. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

## Qué cambia

NetBSD es un Unix libre que todavía sale para los Macintosh de los 80 y los 90. No usa la ROM: habla él con cada chip, y por eso encuentra fallos que con el sistema de Apple no se ven. Al arrancarlo en SOMA MAC salieron cinco, y están corregidos:

- **Memoria virtual del 68030.** Con páginas de más de 256 bytes, los bits que sobran en su descriptor se sumaban a la dirección, y el programa leía de otro sitio.
- **Páginas de menos de 4 KB.** Se confundían las que caían en los mismos 4 KB.
- **Teclado y ratón (ADB): dos órdenes seguidas.** Si el programa mandaba una detrás de otra sin mover los hilos, la segunda no llegaba.
- **Teclas perdidas.** Si el teclado contestaba a una orden y el programa no recogía la respuesta, la tecla se perdía. Ahora se vuelve a avisar de ella.
- **Interrupciones de los 68040.** Los Quadra tienen un segundo modo, pensado para A/UX (el Unix de Apple), en el que el reloj y el teclado avisan por el nivel 6. No estaba.

## Comprobado

- `test_mac_libre_1271`: los cinco casos, con todos los tamaños de página de 256 bytes a 32 KB. Sin los arreglos falla en los cinco.
- NetBSD 10.2 arranca y reconoce memoria, coma flotante, sonido, disquetera, puertos serie, SCSI, vídeo, teclado y ratón en: IIx, IIcx, SE/30, IIci, LC II, LC III, LC 475, Quadra 650 y Performa 630.
- En IIcx, Quadra 650 y LC 475, además, su consola: comprimir y descomprimir en cadena un archivo de 1,6 MB y una cuenta de 4000 pasos con el resultado exacto.
- Las demás pruebas de SOMA MAC siguen bien.
- **Sin comprobar**: el sistema de Apple con las ROM de verdad, que las tiene el autor.

## Lo que no hace

NetBSD no se puede instalar todavía dentro de SOMA MAC: su instalador busca discos SCSI, y los de SOMA MAC van por la ROM. Se ha usado como banco de pruebas, y no va incluido.

## Archivos protegidos

No toca ninguno.
