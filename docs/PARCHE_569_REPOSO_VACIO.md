# Parche 569 — Menos despertares con el escritorio vacío

<!-- SOMA_569_REPOSO_VACIO -->

Sigue la fase 2 (reposo por eventos). Con el escritorio vacío quedaban unos 220 despertares por segundo; los que más, el propio
escritorio (123), `netd` (40) y el servidor web (20).

## El cambio

| Hilo | Antes | Ahora |
|---|---|---|
| Escritorio (`kernel_main`) | duerme como mucho 8 ms | sin ventanas y con SOMA sin trabajo, como mucho 50 ms; con ventanas, 8 ms como antes |
| `httpd` | mira la tabla de conexiones cada 50 ms | espera a que la pila TCP le avise (`tcp_aviso_aceptada`, al establecerse una conexión entrante), y por si acaso mira una vez por segundo; tras atender a alguien, cada 5 ms como antes |
| `wifi-gestor` | cada 100 ms aunque el equipo no tenga tarjeta WiFi | sin tarjeta (no hay nada que buscar ni conectar: esas peticiones ya fallan al momento), cada 2 s |
| `netd` | tras 3 s sin recibir nada, cada 25 ms | tras 30 s, cada 100 ms. Cada envío (`netif_aviso_tx`) lo despierta y lo pone otra vez a 1 ms, porque la respuesta llega enseguida |

El escritorio se sigue despertando al momento con el teclado, el ratón, la consola y las peticiones de pantalla de otros hilos
(parche 560). Lo único que no avisa (una orden que termina, SOMA que acaba) se ve, con el escritorio vacío, como mucho 50 ms
después. Solo lo que llega a `netd` sin haberlo pedido tras 30 s de silencio (un ping, la primera visita al servidor web) espera
como mucho 100 ms.

## Medido (QEMU, `tools/perfil_reposo.py --escenarios vacio`)

| | 568 | 569 |
|---|---|---|
| Despertares por segundo | 219 | 88 (y unos 30 menos pasados 30 s sin red) |
| Tiempo en HLT | 96 % | 98 % |
| `kernel_main` / `httpd` / `wifi-gestor` | 123 / 20 / 10 | 21 / 1 / 0 |

Servidor web encendido, tras 45 s sin tráfico: tres peticiones con `curl` responden en 8-20 ms.

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/gui.c` | tope de 50 ms con el escritorio vacío |
| `src/net/httpd.c` | espera con despertador |
| `src/net/tcp.c`, `tcp.h` | `tcp_aviso_aceptada` |
| `src/net/netif.c`, `netif.h` | `netif_aviso_tx` |
| `src/core/thread.c` | `netd` con despertador y escalón de 100 ms |
| `src/arch/x86_64/iwl.c` | el gestor WiFi sin tarjeta, cada 2 s |
| `tests/stubs_sched.c` | `netif_aviso_tx` para `test_sched` y `test_mutex` |
| `CHANGELOG.md`, `docs/INDICE.md` | el apartado y el índice |

## Comprobado

- `test_sched`, `test_mutex`, `test_tcp_reap`, `test_tcp_rx`, `test_tcp_send`, `test_tcp_446`, `test_wpa`; `make ci`.
- Necesita `make`.
