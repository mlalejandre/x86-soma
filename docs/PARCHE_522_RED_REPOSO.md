# Parche 522 — La red deja de gastar CPU cuando no hay tráfico

<!-- SOMA_522_RED_REPOSO -->

Punto 7 del plan de la caza de fallos. Toca dos archivos protegidos, **con permiso expreso**: `src/net/httpd.c` y la función
`netd_thread_func` de `src/core/thread.c` (el hilo `netd` vive ahí, no en `net.c`; `net.c` no hace falta tocarlo).

## El fallo

- **httpd** (el panel web del puerto 80) miraba 50 veces por segundo si había alguien conectándose, y cada mirada daba vueltas
  durante 1 ms sondeando la tarjeta de red: un 5 % de la CPU sin que nadie se conectase nunca.
- **netd** se despertaba 100 veces por segundo con la red parada.
- **scrcapd** (capturas de pantalla), 40 veces por segundo sin estar grabando.

## El arreglo

- `tcp_accept_listo` (src/net/tcp.c): mira la tabla de conexiones una vez, sin esperar ni sondear la tarjeta (eso ya lo hace
  netd). httpd la usa y duerme entre miradas: 50 ms en reposo y 5 ms durante 2 s después de atender a alguien (una página trae
  varias peticiones seguidas).
- netd: con tráfico, cada 1 ms como antes; hasta 3 s después del último paquete, cada 10 ms; después, cada 25 ms. La primera trama
  tras un reposo largo espera como mucho 25 ms; en cuanto llega, vuelve a cada 1 ms. Los programas que esperan una respuesta
  (navegador, correo, LLM...) siguen vaciando la tarjeta ellos mismos mientras esperan: no les afecta.
- scrcapd: sin grabar, cada 50 ms (la captura con la tecla tarda como mucho eso).

## Medidas (QEMU, escritorio sin ventanas, 10 s)

| Hilo | antes | después |
|---|---|---|
| httpd | 1167 tics (vueltas de 1 ms) | 200 |
| netd | 1000 | 400 |
| scrcapd | 400 | 200 |

El panel web sigue respondiendo: 4 peticiones seguidas a `http://localhost` (reenviado desde el anfitrión), todas 200, en 36–62 ms
(la primera tras el reposo incluye hasta 25 ms de netd).

Nota: el contador de tics de `threads` apunta un tic a cada hilo que se despierta, así que, en hilos que se despiertan mucho y
trabajan poco, exagera su CPU. Lo de httpd sí era gasto real (1 ms de vueltas por cada 21 ms).

## Pruebas

| Prueba | Resultado |
|---|---|
| En QEMU: el panel web responde (4/4 peticiones, 200) | bien |
| `make WERROR=1` en x86_64 y AArch64, `hz_recorrido`, `pruebas-lcm`, pruebas del anfitrión relacionadas | x86_64 y AArch64 compilan sin avisos; `hz_recorrido`: todo bien; `pruebas-lcm`: los 5 grupos bien; pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, noticias, docgen, wiki, zim, paint, correo, partitura, unidades, fuentes, letra, httpd, tcp, red, vpn): 29 bien, ninguna falla |
