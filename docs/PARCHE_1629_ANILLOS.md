# Parche 1629: los anillos de las conexiones se devuelven

<!-- SOMA_1629_ANILLOS -->

Va encima del 1628.

## Qué pasaba

Cada conexión TCP usa un anillo de recepción de 1 MiB (446) y, si envía sin esperar, otro de 128 KiB (1101). Se pedían la primera vez que se usaba cada una de las 48 ranuras y **se quedaban para siempre**: hasta 54 MiB tras un rato de navegador.

Además, con la red en calma nadie atendía el reloj de TCP: una conexión atascada no caducaba hasta la siguiente petición.

## Qué cambia

- Una ranura libre durante **diez segundos** devuelve sus anillos. Antes no: la página siguiente los aprovecha sin pedir otros.
- Una conexión viva nunca los pierde, aunque lleve callada lo que sea.
- El hilo de la red (`netd`) mira el reloj de TCP también en reposo. No se despierta más veces que antes; lo hace cuando ya estaba despierto.
- Al abrir una conexión se dejaban a cero sus 64 KiB de reserva, que casi nunca se usan. Ya no.
- `red` dice cuánto tienen cogido los anillos y cuántos se han devuelto.

| QEMU: abrir una página con 24 imágenes, cerrarla y esperar 14 s | 1627 | 1629 |
|---|---|---|
| Memoria usada con la página abierta | 192,0 MiB | 141,8 MiB |
| Después de cerrarla | 153,5 MiB | 96,0 MiB |

La velocidad no cambia: la ventana de recepción sigue siendo de 1 MiB.

## Pruebas

`tests/test_tcp_anillos_1629.c`, con el `tcp.c` de verdad y un `kmalloc` que cuenta: a los nueve segundos siguen, a los diez se van, una conexión nueva los aprovecha, una viva los conserva dos minutos callada, y al final no queda nada cogido. Las demás de TCP (446, 1101, 133, el fuzzer) pasan igual.
