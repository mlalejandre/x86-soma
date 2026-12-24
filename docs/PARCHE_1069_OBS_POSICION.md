# Parche 1069: observatorio: dónde está el equipo

<!-- SOMA_1069_OBS_POSICION -->

Va encima del 1068. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

`src/apps/obs_pos.[ch]`: un filtro de rejilla (48 x 48 celdas por planta, hasta tres plantas) que mantiene la probabilidad de que el
equipo esté en cada celda.

- Cada segundo, la rejilla pierde algo de memoria y recibe la evidencia de las balizas que se oyen. El error común a todas (la
  antena, la orientación) se descuenta; cada baliza pesa según lo bien situada que está.
- De la rejilla salen la posición, los radios que reúnen el 50, el 68 y el 95 % de la probabilidad, la planta, una prueba ji-cuadrado
  de si las medidas cuadran con el modelo, y la cota de Cramér-Rao.
- Una baliza que deja de cuadrar varias veces seguidas (probando sin ella) se aparta: alguien la ha movido.
- **Sitios**: la huella de un punto (qué se oye y cuánto) con un nombre; se reconoce al volver.
- **Recorrido guiado** y puntos de medida que se toman solos cuando el equipo lleva un rato quieto.
- **Mapa** (opcional, apagado de entrada): manda los identificadores de las redes que se oyen a un servicio de geolocalización, solo
  al pulsar el botón y tras confirmarlo.

Consola: `red observatorio posicion` escribe los cálculos.

## Pruebas

`tests/test_obs_pos.c`: casas simuladas (una y varias plantas, balizas mal situadas, paredes); comprueba que los radios dichos
contienen de verdad al equipo con la frecuencia que dicen.
