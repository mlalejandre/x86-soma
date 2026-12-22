# Parche 956: dos pruebas que se habían quedado atrás

<!-- SOMA_956_PRUEBAS_AL_DIA -->

Las encontró la batería completa (`make test-rapido`, 552 grupos) al final de la noche. Las comprobaciones rápidas del 946 no eligieron la
933 porque del Makefile solo miraban las líneas que nombran una prueba: una variable cambiada no contaba. La 822 es anterior a ellas.
