# SOMA_1116_ESPERAS - las pruebas, en menos tiempo y sin quitar ninguna

Comprobar una tanda costaba casi una hora, y 34 minutos eran de `tools/pruebas_rapidas.py` (dos nucleos). Medido grupo a grupo:

- La prueba del navegador (`tests/test_motor_web_959.py`) tardaba 10 minutos y 15 segundos con 71 segundos de procesador: abria las paginas de una en una y esperaba a cada una.
- Los grupos se repartian por numero de ordenes, no por lo que tardan, y ese ocupaba un nucleo sin usarlo.

## Que cambia

- **La prueba del navegador** abre cada pagina y cada bloque en su proceso, con su propio servidor, cuatro por nucleo. Son las mismas 309 comprobaciones: **de 10:15 a 2:38**. Lo que falla se repite solo
  antes de darlo por malo, y una parte que no comprueba nada cuenta como fallo. `SOMA_WEB_J=1`: como antes. Con un filtro o `--chrome`, tambien.
- **`pruebas_rapidas.py`** recuerda lo que tarda cada grupo (`build/tests/rapidas_tiempos.json`), empieza por los largos, y los que casi solo esperan van por su propia fila.
  La completa apenas baja, de 34 a 32 minutos: son unos 60 de calculo entre dos nucleos, y eso no se quita repartiendo mejor. Con mas nucleos si se nota.
- **Lo que de verdad ahorra**: comprobar el 1115 con `--cambios` y `github_check` ha costado 5 minutos y medio en vez de mas de 40.
- **La norma** (`CLAUDE.md`): en cada parche, `github_check` y las pruebas que el cambio puede romper (`--cambios`); la bateria completa, una vez por tanda y **siempre antes de publicar**. El parche se
  entrega antes de que acabe la completa, diciendolo.

Salio de paso que el bloque 1027 dependia de algo que define el 1024: por separado no iba.
