# Parche 999: los módulos de una web se piden todos a la vez, y cada uno una sola vez

<!-- SOMA_999_MODULOS -->

## Qué falta

- Las peticiones van de cinco en cinco, cada una con su conexión. Con HTTP/2 irían todas por una sola.
- Cuando dos componentes dicen cosas distintas de un mismo elemento con `::slotted`, debe mandar el de fuera; manda el de dentro.
