# Parche 955: usar SOMA desde fuera para probar cada parche

<!-- SOMA_955_SOMA_VIVA -->

Es lo que se ha usado para hacer y comprobar los parches 947 a 954.

    python3 tools/soma_viva.py pendrive CARPETA pen.img
    python3 tools/soma_viva.py arranca --pendrive pen.img --tras 1 --cmds "@2500;teclado es"
    python3 tools/soma_viva.py hace "tecla meta_l; espera 600; escribe notas; tecla ret; espera 1500; foto a"
    python3 tools/soma_viva.py mono --semilla 3 --segundos 240
    python3 tools/soma_viva.py para

Las fotos y el registro serie quedan en `/tmp/soma_viva` (o en `$SOMA_VIVA`, para tener dos a la vez). `make comprueba` (946) dice en
segundos si un cambio rompe las pruebas; esto, si se ve y se usa bien.

El mono usa los menús, las aplicaciones y las teclas de verdad. Con la misma semilla hace lo mismo, aunque los tiempos cambian. Considera
fallo un pánico, un rescate de una aplicación, un desbordamiento de pila o que ningún hilo ceda la CPU.
