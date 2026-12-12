# Parche 748: Consolas más fluida, y retoques

Marcador: `SOMA_748_FLUIDEZ`. Tercer parche de la hoja de ruta de la revisión de Consolas (puntos 12 a 14 y retoques).

## Buscar mientras escribes: hasta 4 veces más rápido

Cada tecla del buscador rehace la lista entera, unos 24.000 juegos. El perfil (gprof) mostró que casi todo el tiempo era
`jt_normaliza`: unos 3 millones de llamadas en la prueba. Los cambios:

- **Caché del catálogo** (`cc_asegura`). De cada juego se guardan, una sola vez, su título normalizado, su clave y el texto por el que también se busca: estudio, editora, género y otros nombres, normalizados y separados por `\001`. Si no hay memoria, se hace como antes.
- **Primero lo que más descarta.** La comprobación del texto buscado va antes que mirar la colección y la carátula. La carátula solo se busca de los juegos que quedan.
- **Las cuentas de la barra lateral, de una pasada.** Antes se recorría el catálogo una vez por consola: 26 veces 24.000.
- El orden de la barra lateral se calcula una vez.

Medido en el equipo de pruebas (-O2, 6.000 ROM y 18.409 juegos de catálogo):

| | Antes | Ahora |
| --- | --- | --- |
| Rehacer la lista sin buscar | 10,5 ms | 5,4 ms |
| Buscando «s» | 10,4 ms | 4,4 ms |
| Buscando «sonic» | 10,4 ms | 2,6 ms |
| Buscando algo que no hay (búsqueda con faltas) | 25,0 ms | 13,9 ms |

`g_ord` pasa a 32 bits. Con el catálogo y la colección llenos caben más de 32.767 fichas, y con 16 bits el orden se rompía.

## De dónde vienen los tirones

Se cuentan, cada segundo, dos cosas distintas:

- **sin pintar** (`g_saltados`): cuadros que la consola emula sin pintarlos porque va atrasada (hilo de la consola);
- **sin mostrar** (`g_perdidos`): cuadros que la consola pintó pero la ventana no llegó a enseñar (interfaz).

Si alguno no es cero, la barra lo dice junto a los fps («57 fps · 3 saltos»). La orden de estado (`megadrive`) lo separa: «N sin pintar y M sin mostrar por segundo». Así se sabe si un tirón viene de la emulación o de la presentación.

## Retoques

- **Pantalla grande.** La ficha de un juego va centrada, con un ancho máximo de 900 px para el texto (antes había líneas de 1.500 px) y una carátula de 320 px.
- **Barra lateral.** Si el nombre de la consola no cabe con «261 / 2307», solo se muestran los tuyos («261»). El nombre ya no se corta.

## Pruebas

`test_mdapp_372` (+5):

- buscar mientras se escribe no se nota: menos de 150 ms con ASan;
- los cuadros que no se muestran se cuentan;
- los saltos salen en la barra y en la orden de estado.
