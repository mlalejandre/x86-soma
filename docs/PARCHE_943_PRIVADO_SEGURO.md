# Parche 943: entrar en modo privado sin memoria ya no borra las cookies normales

<!-- SOMA_943_PRIVADO_SEGURO -->

Lo señaló otra revisión y se ha comprobado leyendo el código. Al entrar en modo privado (831), `wp_privado` copia aparte las
cookies normales (64 KiB) y el almacenamiento de las páginas (`localStorage`), los borra y empieza de cero; al salir los devuelve.
Si no había memoria para la copia de las cookies, o la del almacenamiento fallaba, **se entraba igual**: se borraba lo normal y al
salir no había nada que devolver. Resultado: la persona perdía sus sesiones iniciadas en las webs por entrar en privado con poca
memoria.

## Qué cambia

- `wp_privado(p, 1)` solo borra lo normal si quedó guardado **entero** (cookies y almacenamiento). Si no, suelta lo que hubiera
  reservado y sigue en modo normal (devuelve 0).
- `priv_motor` (navegador) dice si el motor entró, tanto con el motor en ring 3 (la respuesta de `W3C_PRIVADO`) como dentro del
  núcleo; `priv_entra` no aparta las pestañas ni cambia de modo si no entró: se queda todo como estaba y se apunta en el registro.

## Pruebas

- `test_privado_831.py`, 3 comprobaciones nuevas:
  - el `return` va antes del primer `wn_cookie_clear()`;
  - el navegador mira la respuesta del motor;
  - se comprueba antes de apartar las pestañas.
- En QEMU, `navegador privado` sigue en 6 de 6 y `navegador pestanas` en 8 de 8.

El fallo de memoria en sí no se puede provocar en esas pruebas sin un gancho en el motor, así que queda cubierto por la lectura
del código y por las comprobaciones de arriba.
