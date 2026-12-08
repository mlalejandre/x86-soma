# Parche 587 — La hora por la red

<!-- SOMA_587_HORA_RED -->

Cuarta sugerencia de la valoración del sistema: **poner la hora sola**. Hasta ahora SOMA se fiaba del reloj del equipo (RTC): si
la pila del reloj se agotaba o el equipo arrancaba antes Windows con otra zona, la hora quedaba mal para siempre, y con ella la
agenda, los archivos y el correo. Además, el sistema **no comprobaba la caducidad de los certificados** HTTPS: con un reloj del
que no se sabe si está bien, comprobarla podía dejar sin red a quien lo tuviera mal.

## El cambio

- **Sin protocolo nuevo en el núcleo.** El núcleo no habla con Internet y los procesos aislados solo tienen TCP y DNS, así que en
  vez de NTP (UDP) la hora se toma de la cabecera `Date` de respuestas HTTPS pedidas con el cliente aislado de siempre (`netsvc`,
  anillo 3), como hace `tlsdate`. El certificado se comprueba entero (cadena, autoridad, nombre) **salvo las fechas**: con el reloj
  mal no se pueden comprobar, y es justo lo que se quiere arreglar.
- **Varios servidores y acuerdo.** Por defecto se preguntan tres (Google, Cloudflare y Apple, respuestas de pocos bytes, sin cookies
  ni cabeceras propias, sin redirecciones y nunca a través de la pasarela del anfitrión). Hacen falta **al menos dos que coincidan
  en 5 segundos**; si uno miente o solo responde uno, el reloj no se toca. Se toma la mediana del grupo, con la mitad del viaje de
  ida y vuelta como corrección.
- **Cuándo.** Un hilo (`horared`) lo intenta 20 s después de arrancar y luego cada 12 horas; si falla, reintenta a los 2, 5, 15,
  30 y 60 minutos. Duerme en tramos de un minuto (una vez por minuto: nada para el consumo).
- **Qué se cambia.** Si la diferencia pasa de 1 s se escribe el reloj del equipo (CMOS en x86, PL031 en aarch64, en el mismo
  formato que ya use y respetando "reloj local" de Windows) y la cuenta del sistema. Fechas anteriores a 2026 se rechazan.
- **Caducidad de certificados.** En cuanto la hora queda comprobada por la red, el núcleo pasa la hora a TLS y desde entonces se
  rechazan los certificados caducados o aún no válidos (en el núcleo y en los procesos aislados que reciben la hora de él).
- **Orden `hora red`**: sincroniza ya y dice cómo fue (cuántos servidores coincidieron, cuánto se corrigió, si la caducidad ya se
  comprueba). `hora red no` / `hora red si` apagan o encienden la sincronización automática; se guarda en `/etc/hora.conf`
  (`red=no`). `hora` dice también el estado.
- **Servidores propios** (p. ej. los de una empresa): `fuentes=https://a/ https://b/` en `/etc/hora.conf` (solo `https://`, hasta
  tres); cambiar la zona u otros ajustes no los borra.
- La cabecera `Date` se lee en el cliente HTTP (`wn_http_fecha`, formato de RFC 9110) y viaja de `netsvc` al núcleo en la
  respuesta; nada más cambia para el resto de usos del cliente.

## Comprobado

- `tests/test_hora_red_587.c` (nueva, anfitrión): fechas válidas e inválidas (formatos viejos, cortadas, fuera de rango, sin leer
  más allá del final), la cabecera llega a la respuesta con la red simulada, y la regla del acuerdo (uno solo, nadie coincide, uno
  que miente, mediana, justo 5 s). 33 comprobaciones.
- `tests/prueba_hora_red_587.py` (nueva, QEMU): servidores HTTPS en el anfitrión con una autoridad de prueba. Uno bueno y uno que
  miente: no se toca el reloj. Una autoridad desconocida: no cuenta. Dos que coinciden y uno que miente: el reloj salta los 3 días
  y desde entonces se comprueba la caducidad. `hora red no` se guarda sin perder los servidores. 9 de 9.
- `tests/prueba_hora_332.py` y `test_web_origen_390` siguen bien. x86_64 y aarch64 compilan sin avisos. Necesita `make`.
