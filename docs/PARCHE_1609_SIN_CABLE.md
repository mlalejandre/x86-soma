# Parche 1609: sin cable de red, el sistema ya no se para a ratos

<!-- SOMA_1609_SIN_CABLE -->

Va encima del 1608. Sale del primer `BANCO.TXT` del T480s.

## Qué pasaba

El informe traía decenas de líneas `IP: ARP failed for next hop`, y en las escenas donde salían, fotogramas de unos 60 ms (17 en seis segundos, con el escritorio quieto) y un 15 % más de núcleo 0 ocupado sin que el escritorio trabajara más.

La tarjeta de cable tiene una cola de tramas por enviar. Sin cable, la cola se llena y no se vacía. A partir de ahí, cada intento de enviar esperaba un hueco **dando vueltas hasta 50 ms sin soltar el procesador**. Cualquier cosa que pidiera red en segundo plano paraba todo lo del núcleo 0: el escritorio, y también un juego.

## Qué cambia

Con la cola llena y sin enlace, enviar falla en el acto. Lo demás sigue igual: las primeras tramas esperan en la cola y salen al volver el cable, y con cable se espera hueco como antes.

## Pruebas

`tests/test_sin_cable_1609.c`, con la tarjeta de mentira del 443. Con el controlador de antes falla.

En el T480s, por comprobar: que no haya fotogramas de más de 50 ms con el escritorio quieto y sin red.
