# SOMA_1101_RED_SIN_ESPERAS - el navegador ya no se para a esperar a la red

Las webs tardaban mucho mas que en Chrome o Safari y casi todo ese tiempo era de espera, no de trabajo. El navegador descarga muchas cosas a la vez, pero debajo, en el
nucleo, cada operacion de red paraba el proceso entero:

- **Enviar** no volvia hasta que el servidor confirmaba lo enviado: una ida y vuelta completa por cada peticion (y por cada saludo de una conexion cifrada).
- **Cerrar** una conexion esperaba a que el otro lado cerrase tambien, hasta 3 segundos.
- **Preguntar un nombre** (DNS) paraba todo hasta que contestaba: una portada usa veinte servidores distintos.
- **Mirar** una conexion sin nada nuevo costaba 2 ms; con diez abiertas, 20 ms por vuelta.
- Solo cabian **8 conexiones** (4 de HTTP/2), asi que se cerraban y se volvian a abrir sin parar, cada vez con su apreton de manos.

## Que cambia

- `tcp.c`: `tcp_send_ya` copia lo que hay que enviar y vuelve; los reenvios, la ventana y la congestion los mueven los ACK que llegan y un reloj (`tx_reloj`), con el
  tiempo de reenvio medido (RFC 6298, minimo 200 ms; antes, 1 s fijo) y 10 segmentos de salida (RFC 6928). `tcp_close_ya` suelta la conexion y el cierre se acaba solo.
  Un SYN perdido se repite al segundo, no a los dos. `tcp_send` y `tcp_close` siguen igual para el resto del nucleo.
- `dns.c`: `dns_ya` pregunta y vuelve; admite 32 preguntas a la vez, repite a los 0,7 s si se pierde y recuerda las respuestas un minuto.
- `usermode.c` y `unet.c`: las llamadas de red de los procesos no esperan, y con una sola se sabe que conexiones tienen algo.
- 32 conexiones para el navegador (48 en todo el sistema), 16 de HTTP/2, seis por servidor con HTTP/1.1 y 128 nombres recordados.

Lo aprovechan todos los procesos con red: el navegador, las carpetas compartidas, SSH y el tunel cifrado.

## Medidas

SOMA en QEMU con un cable de 60 ms de ida y vuelta (`tools/banco_web/lazo.c`), una pagina con 60 imagenes en 10 servidores:

| | Antes | Ahora |
|---|---|---|
| Sin perdidas | 9,7 s | 1,3 a 1,9 s |
| Con un 3 % de paquetes perdidos | 13,9 s | 2,3 a 2,6 s |

El motor en el banco, webs grabadas servidas con HTTPS de verdad a 30 ms y 100 Mbit/s (`tools/banco_web/red_lejana.py`), hasta el fin de la carga:

| | Con las esperas de antes | Ahora |
|---|---|---|
| marca.com | 10,0 s | 1,3 s |
| elmundo.es | 7,8 s | 1,6 s |
| instant-gaming.com | 4,1 s | 0,9 s |

## Pruebas

- `tests/test_red_1101.c` (en `make test`): la pila de verdad contra un servidor simulado, 247 comprobaciones: cien envios sin gastar tiempo, 400 KB enteros con un 3 y un
  10 % de perdidas en los dos sentidos, ventana cerrada, bufer lleno, cierres, un servidor que desaparece, un SYN perdido y el DNS.
- `sbx test` en QEMU, y una web de verdad por HTTPS y HTTP/2 dentro de SOMA.

## Limites

- En ARM el navegador va dentro del nucleo y sigue con el envio de antes.
- Las conexiones cifradas todavia no se reanudan: cada servidor nuevo cuesta su apreton de manos entero.
