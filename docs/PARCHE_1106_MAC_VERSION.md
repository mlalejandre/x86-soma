# SOMA_1106_MAC_VERSION - la prueba del comprobador de Mac admite versiones nuevas

`tests/test_mac_check_757.py` exigia que `tools/mac_check.py` fuera la version 3 exacta, y el 1103 la subio a 4 porque comprueba mas cosas. Solo falla la prueba (en
`make test` y en GitHub); el comprobador funciona. Ahora pide la 3 o una posterior.
