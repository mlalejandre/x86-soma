# Parche 686 — Tab completa las subórdenes

<!-- SOMA_686_SUBORDENES -->

Muchas órdenes de SOMA tienen subórdenes (`papelera lista|mueve|recupera|vacia`, `copia hacer|lista|restaura|estado`,
`agenda añadir|hoy|mañana…`, `wifi buscar|conectar…`, `textos`, `hoja`, `contactos`, `discos`…). Tab solo completaba nombres de
orden y rutas; ahora, en el primer argumento:

- `papelera <Tab>` abre el menú (658) con lista, mueve, recupera, vacia;
- `papelera re<Tab>` escribe `papelera recupera `.

No hay ninguna lista que mantener: `tc_subordenes` (`terminal_core.c`) las saca de la descripción de cada orden (desde
«nombre » y separadas por `|`), así que cualquier orden nueva que se describa así ya se completa. Con una sola posible no se
propone (suele ser un ejemplo, no una suborden); `help` sigue completando nombres de órdenes; si nada encaja, Tab completa rutas
como siempre. De las 262 órdenes, 43 tienen subórdenes.

Pruebas: `tests/test_terminal_686.c`.
