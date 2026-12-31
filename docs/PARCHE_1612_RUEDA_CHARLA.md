# Parche 1612: la prueba de la rueda conoce la charla de Neo Geo

<!-- SOMA_1612_RUEDA_CHARLA -->

Va encima del 1611. No cambia el sistema, solo una prueba.

`test_rueda_928` fallaba desde el 1418, y con ella la comprobación de GitHub. La prueba busca sitios donde la rueda vaya al revés, y señalaba la charla del ayudante de Neo Geo.

Es una falsa alarma: la charla cuenta desde abajo, con lo último abajo del todo, y girar la rueda hacia arriba enseña lo más antiguo. Es el mismo caso que el historial de la calculadora y la terminal remota, que ya estaban en la lista de excepciones. Se añade a esa lista.
