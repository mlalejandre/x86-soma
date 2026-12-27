# Parche 1231: «conctest» prueba también Mi unidad, y deja de ver fugas donde no las hay

<!-- SOMA_1231_CONC_UNIDADES -->

Va encima del 1230. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Tercero de la serie de estabilidad.

## Mi unidad, con varios hilos a la vez

`conctest` probaba los cerrojos, el montículo y el sistema de archivos en memoria, donde nada espera de verdad. En el pendrive cada lectura y cada escritura cede la CPU a mitad de operación: es donde un fallo entre hilos se nota y donde más duele, porque son los archivos del usuario.

Ahora, si hay Mi unidad, cuatro hilos crean, alargan, cambian un sector, renombran, listan, leen y borran cada uno lo suyo en la misma carpeta (`/usuario/.conctest`, que se quita al acabar), mientras un quinto no deja de poner y quitar archivos. Se comprueba el contenido byte a byte, que cada cual ve su archivo una vez y solo una, y que al final no queda nada. Dice además cuánto esperó la operación más lenta.

## Fugas que no lo eran

«Sin bloques perdidos» fallaba a veces: si otro hilo abría algo por primera vez durante la prueba, su reserva, que es única, contaba como fuga. Ahora, si parece que la hay, la prueba se repite, y solo es una fuga si vuelve a crecer.

## Cómo probarlo

En la Terminal: `conctest`. Conviene hacerlo en el equipo real con el pendrive de siempre: en QEMU el disco responde de otra manera.

## Archivos protegidos

No toca ninguno.
