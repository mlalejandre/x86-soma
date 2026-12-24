# Parche 1070: observatorio: el radar en el espacio

<!-- SOMA_1070_OBS_ESFERA -->

Va encima del 1069. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

- **Esfera** (`obs_gui.c`): proyección ortográfica con giro e inclinación, que se cambia arrastrando o con «Inclinada», «Desde
  arriba» y «De lado». De cada emisor con altura sale un palo hasta el plano del equipo.
- **Altura** (`obs_nucleo.c`, `situa_uno`): el ajuste de cada emisor prueba varias alturas y acepta una distinta de cero solo si
  mejora más de lo que mejoraría por azar (prueba F al 95 %). El signo se acepta si la altura contraria lo explica claramente peor;
  hacen falta medidas a dos alturas.
- **Recorrido guiado** de nueve pasos: en dos sitios, también en el suelo y en alto.
- **Pisos**: cuántos hay encima y debajo y cuánto mide cada uno (Opciones). En un bajo no hay nadie debajo, y eso decide cuando la
  medida sola no distingue.

## Pruebas

`tests/test_obs_nucleo.c` (alturas en una casa simulada: cuántas acierta, ninguna con el signo cambiado), `tests/test_obs_pos.c` y
`tests/test_obs_gui.c`.
