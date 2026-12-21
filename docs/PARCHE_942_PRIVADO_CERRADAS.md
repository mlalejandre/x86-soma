# Parche 942: las pestañas cerradas en privado no sobreviven al modo privado

<!-- SOMA_942_PRIVADO_CERRADAS -->

Lo encontró otra revisión y se ha comprobado aquí. El navegador guarda las 10 últimas pestañas cerradas para reabrirlas con
Ctrl+Mayús+T (822). El modo privado (831) usaba **la misma lista**: al entrar apuntaba cuántas normales había y, al salir, recortaba
la lista a ese número. Pero, con la lista llena, cada pestaña cerrada en privado echa a la más antigua, que es una normal. Así que
al salir:

- se habían perdido pestañas normales cerradas;
- y las privadas que habían quedado por debajo del corte **seguían en la lista**: Ctrl+Mayús+T reabría en modo normal una página
  visitada en privado, con su historial.

Además, en privado, Ctrl+Mayús+T con la lista sin privadas reabría una pestaña **normal** dentro del modo privado.

## Qué cambia

- La lista sale a `src/apps/nav_cerradas.h` (sin dependencias, para poder probarla en el anfitrión) con el modo privado aparte.
- Al entrar en privado, `nc_entra_privado` guarda las cerradas normales y la lista empieza vacía.
- Al salir, `nc_sale_privado` suelta **todas** las privadas y devuelve las normales tal cual, en su orden.
- Entrar o salir dos veces seguidas no pierde nada.
- `browser.c` usa esas funciones en todos los sitios donde tocaba la lista: cerrar, reabrir, entrar, salir y su prueba 822.

## Pruebas

- `tests/test_privado_cerradas_942.c` (2229 comprobaciones):
  - lista llena de normales y 12 pestañas cerradas en privado: al salir están las 10 normales en su orden y ninguna privada;
  - en privado no se reabre una normal; lo último cerrado sale primero;
  - 200 vueltas de entrar y salir cerrando en los dos modos, sin fugas;
  - el caso 4 reproduce la lógica de antes y comprueba que dejaba 3 privadas tras salir.
- `test_privado_831.py` mira que `browser.c` use la lista nueva.
- En QEMU, `navegador pestanas` (8 de 8) y `navegador privado` (6 de 6) siguen bien.
